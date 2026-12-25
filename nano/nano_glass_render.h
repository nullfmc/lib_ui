/*
This file is part of nanoGram,
an unofficial fork of Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtGui/QColor>
#include <QtGui/QImage>

// The Liquid Glass material, plain Qt without other dependencies.
// Edge refraction follows the lens shader of AndroidLiquidGlass by Kyant
// (Apache 2.0), numbers and the lens flex follow Telegram for iOS (GPL).
namespace Nano::Glass {

struct Material {
	QColor tint = QColor(255, 255, 255, 150);
	double radius = -1.;     // negative: a capsule
	double blur = 2.;        // how much the content behind is blurred
	double band = 12.;       // width of the refracting edge
	double shift = 20.;      // how far the edge bends the content
	double saturation = 1.5;
	double magnify = 1.;     // above one for a lens
	double dispersion = 0.;  // rainbow on the edge
	double rim = 0.7;        // the bright line along the edge
	double shadow = 0.12;
};

inline constexpr auto kMargin = 10; // for the shadow around the shape

// Backdrop has its device pixel ratio set, shape is in its logical pixels.
// The result covers the shape with its shadow and lies on whole pixels.
struct Rendered {
	QImage image;
	QPointF position;
};
[[nodiscard]] Rendered Render(
	const QImage &backdrop,
	const QRectF &shape,
	const Material &material);

[[nodiscard]] QImage Blurred(const QImage &image, double radius);

// Stretches while the lens speeds up, squashes while it slows down.
class LensMotion final {
public:
	void jump(QRectF rect);
	void moveTo(QRectF rect);
	void hold(bool held); // pressed: stays lifted
	void follow(bool tight) { _follow = tight; } // stays under the finger
	bool step(double seconds); // false when everything is at rest

	[[nodiscard]] QRectF rect() const;
	[[nodiscard]] QRectF target() const { return _target; }
	[[nodiscard]] double lifted() const { return _lift; }
	[[nodiscard]] bool moving() const { return _moving; }

private:
	bool _follow = false;
	struct Spring {
		double value = 0.;
		double velocity = 0.;
		void step(double target, double stiffness, double damping, double dt);
	};
	QRectF _target;
	QPointF _center;
	QPointF _velocity;
	QPointF _filteredVelocity;
	QPointF _acceleration;
	Spring _scaleX{ 1. }, _scaleY{ 1. }, _driftX, _driftY;
	double _lift = 0.;
	double _left = 0.;
	bool _held = false;
	bool _moving = false;

};

} // namespace Nano::Glass
