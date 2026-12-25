/*
This file is part of nanoGram,
an unofficial fork of Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "nano/nano_glass_render.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Nano::Glass {
namespace {

struct Pixel {
	float r = 0.f;
	float g = 0.f;
	float b = 0.f;
	float a = 0.f;
};

[[nodiscard]] Pixel Sample(const QImage &image, float x, float y) {
	const auto w = image.width();
	const auto h = image.height();
	x = std::clamp(x - 0.5f, 0.f, float(w - 1));
	y = std::clamp(y - 0.5f, 0.f, float(h - 1));
	const auto x0 = int(x);
	const auto y0 = int(y);
	const auto x1 = std::min(x0 + 1, w - 1);
	const auto y1 = std::min(y0 + 1, h - 1);
	const auto fx = x - x0;
	const auto fy = y - y0;
	const auto top = reinterpret_cast<const QRgb*>(image.constScanLine(y0));
	const auto low = reinterpret_cast<const QRgb*>(image.constScanLine(y1));
	const auto mix = [&](auto &&channel) {
		const auto a = channel(top[x0]) * (1.f - fx) + channel(top[x1]) * fx;
		const auto b = channel(low[x0]) * (1.f - fx) + channel(low[x1]) * fx;
		return a * (1.f - fy) + b * fy;
	};
	return {
		mix([](QRgb c) { return float(qRed(c)); }),
		mix([](QRgb c) { return float(qGreen(c)); }),
		mix([](QRgb c) { return float(qBlue(c)); }),
		mix([](QRgb c) { return float(qAlpha(c)); }),
	};
}

struct Edge {
	float distance = 0.f; // negative inside
	float nx = 0.f;       // points outside
	float ny = 0.f;
};

[[nodiscard]] Edge RoundedRect(float x, float y, float hw, float hh, float r) {
	const auto cx = std::abs(x) - (hw - r);
	const auto cy = std::abs(y) - (hh - r);
	const auto ox = std::max(cx, 0.f);
	const auto oy = std::max(cy, 0.f);
	const auto length = std::sqrt(ox * ox + oy * oy);
	auto result = Edge{ length + std::min(std::max(cx, cy), 0.f) - r };
	if (length > 0.0001f) {
		result.nx = ox / length;
		result.ny = oy / length;
	} else if (cx > cy) {
		result.nx = 1.f;
	} else {
		result.ny = 1.f;
	}
	result.nx = std::copysign(result.nx, x);
	result.ny = std::copysign(result.ny, y);
	return result;
}

void BoxPass(const QImage &from, QImage &to, int radius) {
	// horizontal, writes transposed: two calls blur both directions
	const auto w = from.width();
	const auto h = from.height();
	const auto count = 2 * radius + 1;
	const auto stride = to.bytesPerLine() / 4;
	const auto out = reinterpret_cast<QRgb*>(to.bits());
	for (auto y = 0; y != h; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(from.constScanLine(y));
		auto r = 0, g = 0, b = 0, a = 0;
		const auto add = [&](int x, int sign) {
			const auto c = line[std::clamp(x, 0, w - 1)];
			r += sign * qRed(c);
			g += sign * qGreen(c);
			b += sign * qBlue(c);
			a += sign * qAlpha(c);
		};
		for (auto x = -radius; x <= radius; ++x) {
			add(x, 1);
		}
		for (auto x = 0; x != w; ++x) {
			out[x * stride + y] = qRgba(
				r / count,
				g / count,
				b / count,
				a / count);
			add(x + radius + 1, 1);
			add(x - radius, -1);
		}
	}
}

[[nodiscard]] double SoftClamp(double value, double lower, double upper) {
	const auto reach = (upper - lower) / 3.;
	if (reach <= 0.) {
		return std::clamp(value, lower, upper);
	} else if (value < lower) {
		return lower + reach * std::tanh(0.55 * (value - lower) / reach);
	} else if (value > upper) {
		return upper + reach * std::tanh(0.55 * (value - upper) / reach);
	}
	return value;
}

} // namespace

QImage Blurred(const QImage &image, double radius) {
	const auto ratio = image.devicePixelRatio();
	auto result = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	const auto box = int(std::lround(radius * ratio));
	if (box <= 0 || result.isNull()) {
		return result;
	}
	auto turned = QImage(
		result.height(),
		result.width(),
		QImage::Format_ARGB32_Premultiplied);
	for (auto i = 0; i != 2; ++i) {
		BoxPass(result, turned, box);
		BoxPass(turned, result, box);
	}
	result.setDevicePixelRatio(ratio);
	return result;
}

Rendered Render(
		const QImage &backdrop,
		const QRectF &shape,
		const Material &material) {
	const auto ratio = float(backdrop.devicePixelRatio());
	if (backdrop.isNull() || shape.width() < 1. || shape.height() < 1.) {
		return Rendered();
	}
	const auto outer = QRectF(
		shape.topLeft() * ratio,
		shape.size() * ratio
	).adjusted(
		-kMargin * ratio,
		-kMargin * ratio,
		kMargin * ratio,
		kMargin * ratio
	).toAlignedRect();
	const auto width = outer.width();
	const auto height = outer.height();
	const auto reach = int(std::ceil((2. * material.blur + 2.) * ratio));
	const auto used = outer.adjusted(-reach, -reach, reach, reach).intersected(
		backdrop.rect());
	if (used.isEmpty()) {
		return Rendered();
	}
	const auto source = Blurred(backdrop.copy(used), material.blur);
	auto result = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);

	const auto hw = float(shape.width() / 2.);
	const auto hh = float(shape.height() / 2.);
	const auto limit = std::min(hw, hh);
	const auto radius = (material.radius < 0.)
		? limit
		: std::min(float(material.radius), limit);
	const auto band = std::min(float(material.band), limit);
	const auto shift = float(material.shift) * band / float(material.band);
	const auto centerX = float(shape.center().x() - used.x() / ratio);
	const auto centerY = float(shape.center().y() - used.y() / ratio);
	const auto magnify = 1.f / float(material.magnify);
	const auto tint = material.tint;
	const auto tintAlpha = float(tint.alphaF());
	const auto tintR = float(tint.red());
	const auto tintG = float(tint.green());
	const auto tintB = float(tint.blue());
	const auto saturation = float(material.saturation);
	const auto rimPower = float(material.rim);
	const auto shadowPower = float(material.shadow);

	for (auto py = 0; py != height; ++py) {
		const auto line = reinterpret_cast<QRgb*>(result.scanLine(py));
		const auto y = (outer.y() + py + 0.5f) / ratio - float(shape.center().y());
		for (auto px = 0; px != width; ++px) {
			const auto x = (outer.x() + px + 0.5f) / ratio - float(shape.center().x());
			const auto edge = RoundedRect(x, y, hw, hh, radius);
			const auto inside = std::clamp(
				0.5f - edge.distance * ratio,
				0.f,
				1.f);

			auto shadow = 0.f;
			if (inside < 1.f && shadowPower > 0.f) {
				const auto below = RoundedRect(x, y - 2.f, hw, hh, radius);
				const auto t = std::clamp(
					1.f - below.distance / (kMargin - 2.f),
					0.f,
					1.f);
				shadow = shadowPower * t * t * (1.f - inside);
			}
			if (inside <= 0.f) {
				line[px] = qRgba(0, 0, 0, int(shadow * 255.f + 0.5f));
				continue;
			}

			// the edge is a rounded bevel: it shows content from further inside
			const auto depth = std::max(-edge.distance, 0.f);
			auto bend = 0.f;
			if (depth < band) {
				const auto t = 1.f - depth / band;
				bend = (1.f - std::sqrt(std::max(1.f - t * t, 0.f))) * shift;
			}
			const auto sx = centerX + x * magnify - edge.nx * bend;
			const auto sy = centerY + y * magnify - edge.ny * bend;
			auto color = Pixel();
			if (bend == 0.f && magnify == 1.f) {
				const auto c = reinterpret_cast<const QRgb*>(
					source.constScanLine(std::clamp(
						outer.y() + py - used.y(),
						0,
						source.height() - 1)))[std::clamp(
							outer.x() + px - used.x(),
							0,
							source.width() - 1)];
				color = {
					float(qRed(c)),
					float(qGreen(c)),
					float(qBlue(c)),
					float(qAlpha(c)),
				};
			} else {
				color = Sample(source, sx * ratio, sy * ratio);
			}
			if (material.dispersion > 0. && bend > 0.1f) {
				const auto d = float(material.dispersion) * bend;
				color.r = Sample(
					source,
					(sx - edge.nx * d) * ratio,
					(sy - edge.ny * d) * ratio).r;
				color.b = Sample(
					source,
					(sx + edge.nx * d) * ratio,
					(sy + edge.ny * d) * ratio).b;
			}

			const auto luma = color.r * 0.2126f
				+ color.g * 0.7152f
				+ color.b * 0.0722f;
			const auto finish = [&](float value, float target) {
				value = std::clamp(
					luma + (value - luma) * saturation,
					0.f,
					255.f);
				return value + (target - value) * tintAlpha;
			};
			auto r = finish(color.r, tintR);
			auto g = finish(color.g, tintG);
			auto b = finish(color.b, tintB);

			// light comes from the top left, a weaker one from the opposite side
			const auto facing = -(edge.nx * 0.5f + edge.ny * 0.866f);
			const auto power = 0.35f + 0.65f * facing * facing;
			const auto thin = std::clamp(1.4f - depth * 1.1f, 0.f, 1.f);
			const auto wide = std::clamp(1.f - depth / (band * 0.6f), 0.f, 1.f);
			const auto light = rimPower
				* power
				* (thin * 0.75f + wide * wide * 0.14f);
			r += (255.f - r) * light;
			g += (255.f - g) * light;
			b += (255.f - b) * light;

			const auto alpha = inside + shadow * (1.f - inside);
			line[px] = qRgba(
				int(r * inside + 0.5f),
				int(g * inside + 0.5f),
				int(b * inside + 0.5f),
				int(alpha * 255.f + 0.5f));
		}
	}
	return { result, QPointF(outer.topLeft()) / ratio };
}

void LensMotion::Spring::step(
		double target,
		double stiffness,
		double damping,
		double dt) {
	velocity += (-stiffness * (value - target) - damping * velocity) * dt;
	value += velocity * dt;
}

void LensMotion::jump(QRectF rect) {
	*this = LensMotion();
	_target = rect;
	_center = rect.center();
}

void LensMotion::moveTo(QRectF rect) {
	if (!_target.isValid()) {
		jump(rect);
		return;
	}
	_target = rect;
	_moving = true;
}

void LensMotion::hold(bool held) {
	if (_held != held) {
		_held = held;
		_moving = _target.isValid();
	}
}

bool LensMotion::step(double seconds) {
	if (!_moving) {
		return false;
	}
	_left += std::clamp(seconds, 0., 0.05);
	const auto size = _target.size();
	const auto part = std::clamp(
		(std::min(size.width(), size.height()) - 37.) / 33.,
		0.,
		1.);
	const auto mix = [&](double a, double b) { return a + (b - a) * part; };
	const auto points = mix(10., 100.);
	const auto range = [&](double dimension) {
		return std::pair(
			std::max(mix(0.9, 0.75), (dimension - points) / dimension),
			std::min((dimension + points) / dimension, mix(1.1, 1.15)));
	};
	const auto rangeX = range(size.width());
	const auto rangeY = range(size.height());
	const auto normal = mix(2000., 2500.);
	const auto response = mix(0.444, 0.5);
	const auto damping = 4. * M_PI * 1. / response;
	const auto stiffness = std::pow(2. * M_PI / response, 2.);

	constexpr auto kStep = 1. / 480.;
	while (_left >= kStep) {
		const auto dt = kStep;
		_left -= dt;
		// the way to the new place, a little springy
		const auto pull = _follow ? 3600. : 230.;
		const auto pullDamping = _follow ? 120. : 31.;
		const auto away = _center - _target.center();
		_velocity += (away * -pull - _velocity * pullDamping) * dt;
		_center += _velocity * dt;

		const auto weight = 1. - std::exp(-dt / 0.045);
		const auto was = _filteredVelocity;
		_filteredVelocity += (_velocity - _filteredVelocity) * weight;
		const auto speedUp = QPointF(
			(std::abs(_filteredVelocity.x()) - std::abs(was.x())) / dt,
			(std::abs(_filteredVelocity.y()) - std::abs(was.y())) / dt);
		_acceleration += (speedUp - _acceleration) * weight;

		auto sx = 1., sy = 1., dx = 0., dy = 0.;
		const auto ax = _acceleration.x() / normal;
		const auto ay = _acceleration.y() / normal;
		// smooth around zero, a plain sign makes a slow lens tremble
		const auto sign = [](double v) { return std::tanh(v / 120.); };
		const auto stretchX = SoftClamp(
			1. + ax * (rangeX.second - 1.),
			rangeX.first,
			rangeX.second);
		const auto stretchY = SoftClamp(
			1. + ay * (rangeY.second - 1.),
			rangeY.first,
			rangeY.second);
		sx += stretchX - 1.;
		sy += stretchY - 1.;
		dx = (1. - stretchX) * 0.5 * size.width() * sign(_filteredVelocity.x());
		dy = (1. - stretchY) * 0.5 * size.height() * sign(_filteredVelocity.y());
		sy += SoftClamp(
			1. + ax * (rangeY.first - 1.),
			rangeY.first,
			rangeY.second) - 1.;
		sx += SoftClamp(
			1. + ay * (rangeX.first - 1.),
			rangeX.first,
			rangeX.second) - 1.;
		_scaleX.step(sx, stiffness, damping, dt);
		_scaleY.step(sy, stiffness, damping, dt);
		_driftX.step(dx, stiffness, damping, dt);
		_driftY.step(dy, stiffness, damping, dt);

		const auto far = std::hypot(away.x(), away.y());
		const auto fast = std::hypot(_velocity.x(), _velocity.y());
		const auto lift = _held
			? 1.
			: std::clamp(far / 6. + fast / 150., 0., 1.);
		const auto speed = (lift > _lift) ? 22. : 9.;
		_lift += (lift - _lift) * (1. - std::exp(-speed * dt));
	}
	const auto away = _center - _target.center();
	if (!_held
		&& std::hypot(away.x(), away.y()) < 0.1
		&& std::hypot(_velocity.x(), _velocity.y()) < 1.
		&& std::abs(_scaleX.value - 1.) < 0.002
		&& std::abs(_scaleY.value - 1.) < 0.002
		&& _lift < 0.01) {
		jump(_target);
	}
	return _moving;
}

QRectF LensMotion::rect() const {
	// a lifted lens is slightly bigger than the place it lies on
	const auto w = _target.width() * _scaleX.value + 6. * _lift;
	const auto h = _target.height() * _scaleY.value + 6. * _lift;
	const auto c = _center + QPointF(_driftX.value, _driftY.value);
	return QRectF(c.x() - w / 2., c.y() - h / 2., w, h);
}

} // namespace Nano::Glass
