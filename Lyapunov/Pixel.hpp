#pragma once

#include <cstdint>

class Pixel
{
public:
	~Pixel(void)
	{}

	Pixel(void)
	{}

	Pixel(std::uint8_t b, std::uint8_t g, std::uint8_t r, std::uint8_t a):
		b(b),
		g(g),
		r(r),
		a(a)
	{}

	Pixel(const Pixel& src):
		b(src.b),
		g(src.g),
		r(src.r),
		a(src.a)
	{}

	Pixel(Pixel&& src) noexcept:
		b(src.b),
		g(src.g),
		r(src.r),
		a(src.a)
	{
		src.clear();
	}

	const Pixel& operator = (const Pixel&);
	Pixel& operator = (Pixel&&) noexcept;

	void clear(void)
	{
		b = g = r = a = {};
	}

private:
	std::uint8_t b{};
	std::uint8_t g{};
	std::uint8_t r{};
	std::uint8_t a{};
};
