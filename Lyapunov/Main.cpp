#include "Pixel.hpp"
#include "wtaPaint.hpp"
#include "wtaPoint.hpp"

#include <thread>
#include <vector>

static double LyapunovAB(const wta::Point_t& rAB)
{
	auto x(.5);
	double sum{};

	constexpr auto SKIP_ITER(100l);

	for(LONG i{}; i < SKIP_ITER; i++)
	{
		const auto r(i % 2 ? rAB.gety() : rAB.getx());
		x *= r * (1. - x);
	}

	constexpr auto MEASURE_ITER(200l);
	constexpr auto MIN_DERIV(1e-12);

	for(LONG i{}; i < MEASURE_ITER; i++)
	{
		const auto r(i % 2 ? rAB.gety() : rAB.getx());
		x *= r * (1. - x);
		auto deriv(std::fabs(r * (1. - 2. * x)));

		if(deriv < MIN_DERIV)
		{
			deriv = MIN_DERIV;
		}

		sum += std::log(deriv);
	}

	const auto ret(sum / static_cast<double>(MEASURE_ITER));
	return ret;
}

static Pixel HSVtoPixel(double h, double s, double v)
{
	if(h < .0)
	{
		h = .0;
	}

	if(h > 1.)
	{
		h = 1.;
	}

	if(s < .0)
	{
		s = .0;
	}

	if(s > 1.)
	{
		s = 1.;
	}

	if(v < .0)
	{
		v = .0;
	}

	if(v > 1.)
	{
		v = 1.;
	}

	double r{};
	double g{};
	double b{};
	const auto hh(6. * h);
	const auto i(static_cast<LONG>(hh));
	const auto f(hh - static_cast<double>(i));
	const auto p(v * (1. - s));
	const auto q(v * (1. - f * s));
	const auto t(v * (1. - (1. - f) * s));

	switch(i % 6)
	{
	case 0:
		r = v;
		g = t;
		b = p;
		break;
	case 1:
		r = q;
		g = v;
		b = p;
		break;
	case 2:
		r = p;
		g = v;
		b = t;
		break;
	case 3:
		r = p;
		g = q;
		b = v;
		break;
	case 4:
		r = t;
		g = p;
		b = v;
		break;
	case 5:
		r = v;
		g = p;
		b = q;
	}

	constexpr auto pastelFactor(.65);
	r = p + pastelFactor * (r - p);
	g = p + pastelFactor * (g - p);
	b = p + pastelFactor * (b - p);

	constexpr auto clim(255);
	constexpr double flim(clim);
	const auto ri(static_cast<std::uint8_t>(std::clamp(r * flim, .0, flim)));
	const auto gi(static_cast<std::uint8_t>(std::clamp(g * flim, .0, flim)));
	const auto bi(static_cast<std::uint8_t>(std::clamp(b * flim, .0, flim)));
	const Pixel ret(bi, gi, ri, clim);

	return ret;
}

static void FillBlack(const wta::iPoint_t& dim, std::vector<Pixel>& bmp)
{
	const std::size_t sz(dim.mul());
	const Pixel p(0, 0, 0, 255);
	bmp.assign(sz, p);
}

static void RenderSlice(const wta::iPoint_t& dim, std::vector<Pixel>& bmp, LONG py0, LONG py1)
{
	auto draw(dim);

	if(dim.getx() > dim.gety())
	{
		draw.setx(dim.gety());
		draw.sety(dim.gety());
	}
	else
	{
		draw.setx(dim.getx());
		draw.sety(dim.getx());
	}

	const auto draw1(draw - 1);
	const wta::Point_t fdraw1(draw1);
	auto off(dim - draw);
	off /= 2;

	const auto startY(std::max(0l, py0));
	const auto endY(std::min(draw.gety(), py1));
	constexpr auto lMin(-2.);
	constexpr auto lMax(1.);
	constexpr auto rMin(2.);
	constexpr auto rMax(4.);
	constexpr auto rMed(rMax - rMin);

	for(auto py(startY); py < endY; py++)
	{
		for(LONG px{}; px < draw.getx(); px++)
		{
			const wta::Point_t pt(px, py);
			const auto uv(pt / fdraw1);
			auto rAB(uv * rMed);
			rAB += rMin;

			const auto lambda0(LyapunovAB(rAB));
			const auto lambda(std::clamp(lambda0, lMin, lMax));
			const auto t((lambda - lMin) / (lMax - lMin));
			// палитра: жЄлто-зелЄный ~0.25 -> красно-пурпурный ~0.85
			const auto hue(.25 + .6 * t);
			// насыщенность и €ркость усилены по красному (t -> 1)
			const auto sat(.35 + .6 * t);
			const auto val(.85 + .15 * t);
			const auto col(HSVtoPixel(hue, sat, val));
			const auto pi(pt + off);
			const auto idx(pi.igetx() + pi.igety() * dim.getx());
			bmp[idx] = col;
		}
	}
}

static void RenderLyapunovMT(const wta::iPoint_t& dim, std::vector<Pixel>& bmp)
{
	FillBlack(dim, bmp);

	const auto hw(std::thread::hardware_concurrency());
	const auto threads(hw ? hw : 4u);
	const auto drawH(dim.min());
	const auto slice0(drawH / static_cast<LONG>(threads));
	const auto slice(std::max(1l, slice0));
	std::vector<std::thread> pool;

	for(UINT i{}; i < threads; i++)
	{
		const auto y0(static_cast<LONG>(i) * slice);
		const auto y1(i + 1 == threads ? drawH : y0 + slice);

		pool.emplace_back([&dim, &bmp, y0, y1]()
		{
			RenderSlice(dim, bmp, y0, y1);
		});
	}

	for(auto& t : pool)
	{
		if(t.joinable())
		{
			t.join();
		}
	}
}

static void PaintDIB(const wta::iPoint_t& dim, const std::vector<Pixel>& bmp)
{
	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = static_cast<DWORD>(sizeof(BITMAPINFOHEADER));
	bmi.bmiHeader.biWidth = dim.getx();
	bmi.bmiHeader.biHeight = -dim.gety();
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	StretchDIBits(dim.getHDC(), 0, 0, dim.getx(), dim.gety(), 0, 0, dim.getx(), dim.gety(), bmp.data(),
		&bmi, DIB_RGB_COLORS, SRCCOPY);
}

static void RedrawClient(HWND hwnd, const wta::iPoint_t& dim, std::vector<Pixel>& bmp)
{
	if(dim.getx() <= 0 || dim.gety() <= 0)
	{
		return;
	}

	const std::size_t sz(dim.mul());
	bmp.resize(sz);
	RenderLyapunovMT(dim, bmp);
	InvalidateRect(hwnd, nullptr, FALSE);
	UpdateWindow(hwnd);
}

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	LRESULT ret{};
	static wta::iPoint_t Dimensions;
	static std::vector<Pixel> bmp;

	switch(msg)
	{
	case WM_DESTROY:
		PostQuitMessage(0);
		break;

	case WM_ERASEBKGND:
		ret = 1;
		break;

	case WM_KEYDOWN:
		if(wParam == VK_ESCAPE)
		{
			PostMessageW(hwnd, WM_CLOSE, wParam, lParam);
		}
		break;

	case WM_PAINT:
	{
		const wta::Paint_t pnt(hwnd);
		pnt.fill();
		auto hdc(pnt.getHDC());
		auto rc(pnt.getRECT());
		Dimensions = wta::iPoint_t(hdc, rc.right, rc.bottom);

		if(const std::size_t sz(Dimensions.mul());
			bmp.empty() || bmp.size() != sz)
		{
			bmp.resize(sz);
			RenderLyapunovMT(Dimensions, bmp);
		}

		PaintDIB(Dimensions, bmp);
		break;
	}

	case WM_SIZE:
		Dimensions.setx(LOWORD(lParam));
		Dimensions.sety(HIWORD(lParam));
		RedrawClient(hwnd, Dimensions, bmp);
		break;

	default:
		ret = DefWindowProcW(hwnd, msg, wParam, lParam);
	}

	return ret;
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
	const WNDCLASSEXW wc
	{
		.cbSize{sizeof(WNDCLASSEXW)},
		.style{CS_HREDRAW | CS_VREDRAW},
		.lpfnWndProc{WindowProc},
		.cbClsExtra{},
		.cbWndExtra{},
		.hInstance{hInstance},
		.hIcon{LoadIconW(nullptr, IDI_APPLICATION)},
		.hCursor{LoadCursorW(nullptr, IDC_ARROW)},
		.hbrBackground{static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))},
		.lpszMenuName{nullptr},
		.lpszClassName{L"LyapunovClass"},
		.hIconSm{nullptr}
	};

	if(!RegisterClassExW(&wc))
	{
		return static_cast<int>(GetLastError());
	}

	const wta::iPoint_t Dimensions(800);
	auto hwnd(CreateWindowExW(0, wc.lpszClassName, L"Lyapunov Fractal", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		Dimensions.getx(), Dimensions.gety(), nullptr, nullptr, hInstance, nullptr));

	if(!hwnd)
	{
		return static_cast<int>(GetLastError());
	}

	ShowWindow(hwnd, nCmdShow);
	UpdateWindow(hwnd);

	MSG msg{};

	while(GetMessageW(&msg, nullptr, 0, 0))
	{
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	return static_cast<int>(msg.wParam);
}
