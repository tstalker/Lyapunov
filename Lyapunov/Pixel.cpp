#include "Pixel.hpp"

auto Pixel::operator = (const Pixel& src)
-> const Pixel&
{
	b = src.b;
	g = src.g;
	r = src.r;
	a = src.a;
	return *this;
}

auto Pixel::operator = (Pixel&& src) noexcept
-> Pixel&
{
	b = src.b;
	g = src.g;
	r = src.r;
	a = src.a;
	src.clear();
	return *this;
}
