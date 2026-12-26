// This file is part of nanoGram, an unofficial fork of Telegram Desktop.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/nano_cupertino.h"

#include "base/event_filter.h"
#include "nano/nano_glass_render.h"
#include "ui/effects/animations.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "styles/palette.h"

#include <QtGui/QPainterPath>
#include <QtGui/QtEvents>

namespace Ui::Cupertino {
namespace {

constexpr auto kSheetName = "nanoGlassSheet";
constexpr auto kPart = 4; // the picture behind is blurred at a quarter size

bool EnabledValue = false;

[[nodiscard]] bool Dark() {
	return st::windowBg->c.lightness() < 128;
}

// Everything the window shows below the widget.
void RenderBelow(QPainter &p, QWidget *widget, QWidget *top) {
	auto chain = std::vector<QWidget*>();
	for (auto w = widget; w && w != top; w = w->parentWidget()) {
		chain.push_back(w);
	}
	auto parent = top;
	for (auto i = chain.rbegin(); i != chain.rend(); ++i) {
		const auto next = *i;
		const auto position = parent->mapTo(top, QPoint());
		parent->render(
			&p,
			position,
			QRegion(parent->rect()),
			QWidget::RenderFlags());
		for (const auto child : parent->children()) {
			if (child == next) {
				break;
			}
			const auto sibling = qobject_cast<QWidget*>(child);
			if (sibling
				&& !sibling->isWindow()
				&& !sibling->isHidden()
				&& !sibling->size().isEmpty()) {
				RenderWidget(p, sibling, position + sibling->pos());
			}
		}
		parent = next;
	}
}

[[nodiscard]] QImage PrepareBehind(not_null<QWidget*> widget) {
	// menus are windows of their own, look at the window below them
	auto from = widget->isWindow() ? widget->parentWidget() : widget.get();
	while (from && from->window()->windowType() == Qt::Popup) {
		from = from->window()->parentWidget();
	}
	if (!from) {
		return QImage();
	}
	const auto top = from->window();
	const auto size = top->size();
	if (size.isEmpty()) {
		return QImage();
	}
	auto full = QImage(size, QImage::Format_ARGB32_Premultiplied);
	full.fill(st::windowBg->c);
	{
		auto p = QPainter(&full);
		if (widget->isWindow()) {
			RenderWidget(p, top);
		} else {
			RenderBelow(p, widget, top);
		}
	}
	auto small = full.scaled(
		std::max(size.width() / kPart, 1),
		std::max(size.height() / kPart, 1),
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	auto blurred = Images::BlurLargeImage(std::move(small), 7);

	// light: multiplied, dark: screened, so it is mixed with the base first
	const auto dark = Dark();
	auto p = QPainter(&blurred);
	p.fillRect(
		blurred.rect(),
		dark ? QColor(0, 0, 0, 178) : QColor(255, 255, 255, 168));
	p.end();
	return blurred;
}

class Sheet final : public RpWidget {
public:
	Sheet(QWidget *parent, SheetDescriptor &&descriptor)
	: RpWidget(parent)
	, _owner(descriptor.widget)
	, _inner(std::move(descriptor.inner))
	, _suitable(std::move(descriptor.suitable))
	, _radius(descriptor.radius) {
		setObjectName(QString::fromLatin1(kSheetName));
		setAttribute(Qt::WA_TransparentForMouseEvents);
		_owner->sizeValue() | rpl::on_next([=](QSize size) {
			setGeometry(QRect(QPoint(), size));
		}, lifetime());
		base::install_event_filter(this, _owner, [=](not_null<QEvent*> e) {
			const auto type = e->type();
			if (type == QEvent::Hide) {
				_behind = QImage();
			} else if (type == QEvent::ChildAdded && !_raising) {
				_raising = true;
				crl::on_main(this, [=] {
					_raising = false;
					raise();
				});
			}
			return base::EventFilterResult::Continue;
		});
		show();
	}

	void paint(QPainter &p) {
		if (!EnabledValue || (_suitable && !_suitable())) {
			return;
		}
		const auto inner = _inner();
		if (inner.isEmpty() || _rendering) {
			return;
		}
		if (_behind.isNull()) {
			_rendering = true;
			_behind = PrepareBehind(_owner);
			_rendering = false;
			if (_behind.isNull()) {
				return;
			}
		}
		auto from = QPoint();
		if (_owner->isWindow()) {
			auto below = _owner->parentWidget();
			while (below && below->window()->windowType() == Qt::Popup) {
				below = below->window()->parentWidget();
			}
			if (below) {
				from = _owner->pos() - below->window()->mapToGlobal(QPoint());
			}
		} else {
			from = _owner->mapTo(_owner->window(), QPoint());
		}
		const auto dark = Dark();
		p.save();
		auto hq = PainterHighQualityEnabler(p);
		p.setCompositionMode(dark
			? QPainter::CompositionMode_Screen
			: QPainter::CompositionMode_Multiply);
		const auto source = QRectF(
			QPointF(from + inner.topLeft()) / kPart,
			QSizeF(inner.size()) / kPart);
		const auto part = source.intersected(
			QRectF(_behind.rect())).isEmpty()
				? QRectF(_behind.rect())
				: source;

		// rounded, the corners are transparent while the box is animated
		auto brush = QBrush(_behind);
		brush.setTransform(QTransform::fromTranslate(
			inner.x(),
			inner.y()
		).scale(
			inner.width() / part.width(),
			inner.height() / part.height()
		).translate(-part.x(), -part.y()));
		p.setPen(Qt::NoPen);
		p.setBrush(brush);
		p.drawRoundedRect(QRectF(inner), _radius, _radius);
		p.setCompositionMode(QPainter::CompositionMode_SourceAtop);

		// the light on the edge
		const auto area = QRectF(inner).adjusted(0.5, 0.5, -0.5, -0.5);
		auto light = QLinearGradient(area.topLeft(), area.bottomRight());
		light.setColorAt(0., QColor(255, 255, 255, dark ? 84 : 255));
		light.setColorAt(0.45, QColor(255, 255, 255, dark ? 20 : 90));
		light.setColorAt(1., QColor(255, 255, 255, dark ? 56 : 220));
		p.setPen(QPen(QBrush(light), 1.));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(area, _radius, _radius);
		p.restore();
	}

private:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		paint(p);
	}

	const not_null<RpWidget*> _owner;
	const Fn<QRect()> _inner;
	const Fn<bool()> _suitable;
	const int _radius = 0;
	QImage _behind;
	bool _raising = false;
	bool _rendering = false;

};

struct DropState {
	Nano::Glass::LensMotion lens;
	Animations::Basic animation;
	Fn<void()> repaint;
	crl::time last = 0;
};

[[nodiscard]] DropState &StateFor(not_null<RpWidget*> owner) {
	static auto Map = base::flat_map<RpWidget*, not_null<DropState*>>();
	const auto raw = owner.get();
	const auto i = Map.find(raw);
	if (i != end(Map)) {
		return *i->second;
	}
	const auto state = owner->lifetime().make_state<DropState>();
	state->animation.init([=](crl::time now) {
		const auto passed = state->last ? (now - state->last) : crl::time(8);
		state->last = now;
		const auto alive = state->lens.step(passed / 1000.);
		if (state->repaint) {
			state->repaint();
		}
		return alive;
	});
	owner->lifetime().add([=] { Map.remove(raw); });
	Map.emplace(raw, state);
	return *state;
}

} // namespace

void PaintDrop(
		QPainter &p,
		not_null<RpWidget*> owner,
		DropDescriptor &&descriptor) {
	auto &state = StateFor(owner);
	auto &lens = state.lens;
	state.repaint = std::move(descriptor.repaint);
	const auto &place = descriptor.place;
	const auto was = lens.target();
	if (!was.isValid()
		|| was.size() != place.size()
		|| std::abs(was.center().y() - place.center().y()) > 0.5) {
		lens.jump(place);
	} else if (was != place) {
		lens.moveTo(place);
	}
	lens.hold(descriptor.held);
	lens.follow(descriptor.follow);
	if (lens.moving() && !state.animation.animating()) {
		state.last = 0;
		state.animation.start();
	}

	const auto lift = lens.lifted();
	const auto rect = lens.rect();
	const auto grow = QPointF(rect.width(), rect.height()) * 0.14 * lift;
	const auto shape = rect.adjusted(-grow.x(), -grow.y(), grow.x(), grow.y());
	descriptor.track(p, rect.center().x());

	const auto dark = Dark();
	const auto reach = Nano::Glass::kMargin + 6;
	const auto area = shape.toAlignedRect().adjusted(
		-reach,
		-reach,
		reach,
		reach);
	const auto ratio = style::DevicePixelRatio();
	auto under = QImage(
		area.size() * ratio,
		QImage::Format_ARGB32_Premultiplied);
	under.setDevicePixelRatio(ratio);
	under.fill(dark ? QColor(38, 46, 56) : QColor(250, 250, 252));
	{
		auto q = QPainter(&under);
		q.translate(-area.topLeft());
		descriptor.track(q, rect.center().x());
	}
	const auto height = shape.height();
	auto material = Nano::Glass::Material();
	material.blur = 0.;
	material.band = height * 0.42;
	material.shift = height * 0.55 * lift;
	material.magnify = 1. + 0.12 * lift;
	material.dispersion = 0.1 * lift;
	material.saturation = 1. + 0.15 * lift;
	material.rim = 0.35 + 0.6 * lift;
	material.shadow = 0.16 + 0.08 * lift;
	material.tint = QColor(255, 255, 255);
	material.tint.setAlphaF(1. - 0.92 * lift);
	const auto glass = Nano::Glass::Render(
		under,
		shape.translated(-area.topLeft()),
		material);
	p.drawImage(glass.position + QPointF(area.topLeft()), glass.image);
}

void AttachSliderDrop(
		not_null<RpWidget*> slider,
		Fn<std::optional<DropDescriptor>()> descriptor) {
	const auto parent = slider->parentWidget();
	if (!parent) {
		return;
	}
	const auto drop = CreateChild<RpWidget>(parent);
	drop->setAttribute(Qt::WA_TransparentForMouseEvents);
	const auto weak = QPointer<QWidget>(drop);
	slider->lifetime().add([=] { delete weak.data(); });
	const auto margin = style::ConvertScale(24);
	const auto place = [=] {
		if (!slider->isVisible()) {
			drop->hide();
			return;
		}
		// rows are often as low as the slider, so look for a roomy parent
		auto to = slider->parentWidget();
		const auto wanted = [&] {
			return QRect(
				slider->mapTo(to, QPoint()),
				slider->size()
			).marginsAdded({ 0, margin / 2, 0, margin / 2 });
		};
		for (auto i = 0; i != 3; ++i) {
			const auto next = to->parentWidget();
			if (to->isWindow()
				|| !next
				|| to->rect().contains(wanted())) {
				break;
			}
			to = next;
		}
		if (drop->parentWidget() != to) {
			drop->setParent(to);
			drop->raise();
		}
		const auto geometry = QRect(
			slider->mapTo(to, QPoint()),
			slider->size()
		).marginsAdded({ margin, margin, margin, margin });
		if (drop->geometry() != geometry) {
			drop->setGeometry(geometry);
			drop->raise();
		}
		drop->show();
	};
	rpl::combine(
		slider->geometryValue(),
		slider->shownValue()
	) | rpl::on_next([=] {
		place();
	}, slider->lifetime());
	base::install_event_filter(drop, slider, [=](not_null<QEvent*> e) {
		if (e->type() == QEvent::Hide) {
			drop->hide();
		}
		return base::EventFilterResult::Continue;
	});
	drop->paintRequest() | rpl::on_next([=] {
		auto now = descriptor();
		if (!now) {
			return;
		}
		auto p = QPainter(drop);
		const auto shift = QPointF(margin, margin);
		p.translate(shift);
		now->repaint = [=] { drop->update(); };
		PaintDrop(p, drop, std::move(*now));
	}, drop->lifetime());
	slider->paintRequest() | rpl::on_next([=] {
		// painted together, but asked from the paint of the slider
		crl::on_main(drop, [=] {
			place();
			drop->update();
		});
	}, drop->lifetime());
}

bool Enabled() {
	return EnabledValue;
}

void SetEnabled(bool enabled) {
	EnabledValue = enabled;
}

namespace {

auto PlainSurfacesValue = false;

} // namespace

bool PlainSurfaces() {
	return PlainSurfacesValue;
}

void SetPlainSurfaces(bool plain) {
	PlainSurfacesValue = plain;
}

void AttachSheet(SheetDescriptor &&descriptor) {
	const auto parent = descriptor.widget;
	CreateChild<Sheet>(parent.get(), std::move(descriptor));
}

void PaintSheet(QPainter &p, not_null<QWidget*> widget) {
	for (const auto child : widget->children()) {
		if (const auto sheet = dynamic_cast<Sheet*>(child)) {
			sheet->paint(p);
		}
	}
}

} // namespace Ui::Cupertino
