// This file is part of nanoGram, an unofficial fork of Telegram Desktop.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

#include <QtCore/QRectF>
#include <optional>

class QImage;
class QPainter;
class QString;
class QWidget;

namespace Ui {
class RpWidget;
} // namespace Ui

namespace style {

// The family instead of the default one, before the fonts are started.
void SetNanoFontFamily(const QString &family);

} // namespace style

// nanoGram: controls, menus and boxes in the Liquid Glass style.
namespace Ui::Cupertino {

[[nodiscard]] bool Enabled();
void SetEnabled(bool enabled);

// Pages and cards take plain palette colors, without the accent tint.
[[nodiscard]] bool PlainSurfaces();
void SetPlainSurfaces(bool plain);

// Turns an opaque panel to a sheet of glass: the blurred window behind it
// shines through the finished picture of the panel, whatever paints it.
struct SheetDescriptor {
	not_null<RpWidget*> widget;
	Fn<QRect()> inner;
	Fn<bool()> suitable;
	int radius = 0;
};
void AttachSheet(SheetDescriptor &&descriptor);

// The drop of switches and sliders: white at rest, a clear lens while it is
// held or moves. It lives as long as the widget does.
struct DropDescriptor {
	QRectF place; // where the drop has to lie now
	bool held = false;
	bool follow = false; // dragged, so no springs on the way
	Fn<void(QPainter &p, double x)> track; // for the drop centered at x
	Fn<void()> repaint;
};
void PaintDrop(
	QPainter &p,
	not_null<RpWidget*> owner,
	DropDescriptor &&descriptor);

// A drop bigger than its slider lies over it, in the parent of the slider.
void AttachSliderDrop(
	not_null<RpWidget*> slider,
	Fn<std::optional<DropDescriptor>()> descriptor);

// For panels which grab their children one by one.
void PaintSheet(QPainter &p, not_null<QWidget*> widget);

} // namespace Ui::Cupertino
