// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/checkbox.h"

#include "ui/nano_cupertino.h"

#include "ui/effects/ripple_animation.h"
#include "ui/screen_reader_mode.h"
#include "ui/basic_click_handlers.h"
#include "ui/ui_utility.h"
#include "ui/painter.h"
#include "styles/palette.h"

#include <QtGui/QtEvents>
#include <QtGui/QPainterPath>
#include <QtCore/QtMath>

namespace Ui {

AbstractCheckView::AbstractCheckView(int duration, bool checked, Fn<void()> updateCallback)
: _duration(duration)
, _checked(checked)
, _updateCallback(std::move(updateCallback)) {
}

void AbstractCheckView::setChecked(bool checked, anim::type animated) {
	const auto changed = (_checked != checked);
	_checked = checked;
	if (animated == anim::type::instant) {
		finishAnimating();
		if (_updateCallback) {
			_updateCallback();
		}
	} else if (changed) {
		_toggleAnimation.start(
			[=] { if (_updateCallback) _updateCallback(); },
			_checked ? 0. : 1.,
			_checked ? 1. : 0.,
			_duration);
	}
	checkedChangedHook(animated);
	if (changed) {
		_checks.fire_copy(_checked);
	}
}

void AbstractCheckView::setUpdateCallback(Fn<void()> updateCallback) {
	_updateCallback = std::move(updateCallback);
}

void AbstractCheckView::update() {
	if (_updateCallback) {
		_updateCallback();
	}
}

void AbstractCheckView::finishAnimating() {
	_toggleAnimation.stop();
}

float64 AbstractCheckView::currentAnimationValue() {
	return _toggleAnimation.value(_checked ? 1. : 0.);
}

bool AbstractCheckView::animating() const {
	return _toggleAnimation.animating();
}

ToggleView::ToggleView(
	const style::Toggle &st,
	bool checked,
	Fn<void()> updateCallback)
: AbstractCheckView(st.duration, checked, std::move(updateCallback))
, _st(&st) {
}

QSize ToggleView::getSize() const {
	return QSize(2 * _st->border + _st->diameter + _st->width, 2 * _st->border + _st->diameter);
}

void ToggleView::setStyle(const style::Toggle &st) {
	_st = &st;
}

void ToggleView::paint(QPainter &p, int left, int top, int outerWidth) {
	// nanoGram: Material 3 switch in the place of the old toggle.
	const auto size = getSize();
	const auto rect = QRectF(style::rtlrect(
		left,
		top,
		size.width(),
		size.height(),
		outerWidth));
	const auto height = rect.height() - 2. * _st->shift;
	const auto width = std::min(rect.width(), height * 52. / 32.);
	const auto track = QRectF(
		rect.x() + (rect.width() - width) / 2.,
		rect.y() + (rect.height() - height) / 2.,
		width,
		height);
	Material::PaintSwitch(p, track, {
		.toggled = currentAnimationValue(),
		.disabled = _locked,
	});
}

void ToggleView::paintXV(QPainter &p, int left, int top, int outerWidth, float64 toggled, const QBrush &brush) {
	Expects(_st->vsize > 0);
	Expects(_st->stroke > 0);

	const auto stroke = (0. + _st->stroke) / M_SQRT2;
	if (toggled < 1) {
		// Just X or X->V.
		const auto xSize = 0. + _st->xsize;
		const auto xLeft = left + (_st->diameter - xSize) / 2.;
		const auto xTop = top + (_st->diameter - xSize) / 2.;
		QPointF pathX[] = {
			{ xLeft, xTop + stroke },
			{ xLeft + stroke, xTop },
			{ xLeft + (xSize / 2.), xTop + (xSize / 2.) - stroke },
			{ xLeft + xSize - stroke, xTop },
			{ xLeft + xSize, xTop + stroke },
			{ xLeft + (xSize / 2.) + stroke, xTop + (xSize / 2.) },
			{ xLeft + xSize, xTop + xSize - stroke },
			{ xLeft + xSize - stroke, xTop + xSize },
			{ xLeft + (xSize / 2.), xTop + (xSize / 2.) + stroke },
			{ xLeft + stroke, xTop + xSize },
			{ xLeft, xTop + xSize - stroke },
			{ xLeft + (xSize / 2.) - stroke, xTop + (xSize / 2.) },
		};
		for (auto &point : pathX) {
			point = style::rtlpoint(point, outerWidth);
		}
		if (toggled > 0) {
			// X->V.
			const auto vSize = 0. + _st->vsize;
			const auto fSize = (xSize + vSize - 2. * stroke);
			const auto vLeft = left + (_st->diameter - fSize) / 2.;
			const auto vTop = 0. + xTop + _st->vshift;
			QPointF pathV[] = {
				{ vLeft, vTop + xSize - vSize + stroke },
				{ vLeft + stroke, vTop + xSize - vSize },
				{ vLeft + vSize - stroke, vTop + xSize - 2 * stroke },
				{ vLeft + fSize - stroke, vTop },
				{ vLeft + fSize, vTop + stroke },
				{ vLeft + vSize, vTop + xSize - stroke },
				{ vLeft + vSize, vTop + xSize - stroke },
				{ vLeft + vSize - stroke, vTop + xSize },
				{ vLeft + vSize - stroke, vTop + xSize },
				{ vLeft + vSize - stroke, vTop + xSize },
				{ vLeft + vSize - 2 * stroke, vTop + xSize - stroke },
				{ vLeft + vSize - 2 * stroke, vTop + xSize - stroke },
			};
			for (auto &point : pathV) {
				point = style::rtlpoint(point, outerWidth);
			}
			p.fillPath(anim::interpolate(pathX, pathV, toggled), brush);
		} else {
			// Just X.
			p.fillPath(anim::path(pathX), brush);
		}
	} else {
		// Just V.
		const auto xSize = 0. + _st->xsize;
		const auto xTop = top + (_st->diameter - xSize) / 2.;
		const auto vSize = 0. + _st->vsize;
		const auto fSize = (xSize + vSize - 2. * stroke);
		const auto vLeft = left + (_st->diameter - (_st->xsize + _st->vsize - 2. * stroke)) / 2.;
		const auto vTop = 0. + xTop + _st->vshift;
		QPointF pathV[] = {
			{ vLeft, vTop + xSize - vSize + stroke },
			{ vLeft + stroke, vTop + xSize - vSize },
			{ vLeft + vSize - stroke, vTop + xSize - 2 * stroke },
			{ vLeft + fSize - stroke, vTop },
			{ vLeft + fSize, vTop + stroke },
			{ vLeft + vSize, vTop + xSize - stroke },
			{ vLeft + vSize, vTop + xSize - stroke },
			{ vLeft + vSize - stroke, vTop + xSize },
			{ vLeft + vSize - stroke, vTop + xSize },
			{ vLeft + vSize - stroke, vTop + xSize },
			{ vLeft + vSize - 2 * stroke, vTop + xSize - stroke },
			{ vLeft + vSize - 2 * stroke, vTop + xSize - stroke },
		};

		p.fillPath(anim::path(pathV), brush);
	}
}

QSize ToggleView::rippleSize() const {
	return getSize() + 2 * QSize(_st->rippleAreaPadding, _st->rippleAreaPadding);
}

QImage ToggleView::prepareRippleMask() const {
	auto size = rippleSize();
	return RippleAnimation::RoundRectMask(size, size.height() / 2);
}

bool ToggleView::checkRippleStartPosition(QPoint position) const {
	return QRect(QPoint(0, 0), rippleSize()).contains(position);
}

void ToggleView::setLocked(bool locked) {
	if (_locked != locked) {
		_locked = locked;
		update();
	}
}

CheckView::CheckView(const style::Check &st, bool checked, Fn<void()> updateCallback) : AbstractCheckView(st.duration, checked, std::move(updateCallback))
, _st(&st) {
}

QSize CheckView::getSize() const {
	return QSize(_st->diameter, _st->diameter);
}

void CheckView::setStyle(const style::Check &st) {
	_st = &st;
}

void CheckView::paint(QPainter &p, int left, int top, int outerWidth) {
	// nanoGram: Material 3 checkbox.
	const auto rect = QRectF(style::rtlrect(
		left,
		top,
		_st->diameter,
		_st->diameter,
		outerWidth));
	Material::PaintCheckbox(
		p,
		rect,
		{ .toggled = currentAnimationValue() },
		_untoggledOverride);
}

QSize CheckView::rippleSize() const {
	return getSize() + 2 * QSize(_st->rippleAreaPadding, _st->rippleAreaPadding);
}

QImage CheckView::prepareRippleMask() const {
	return RippleAnimation::EllipseMask(rippleSize());
}

bool CheckView::checkRippleStartPosition(QPoint position) const {
	return QRect(QPoint(0, 0), rippleSize()).contains(position);
}

void CheckView::setUntoggledOverride(
		std::optional<QColor> untoggledOverride) {
	_untoggledOverride = untoggledOverride;
	update();
}

Fn<void()> CheckView::PrepareNonToggledError(
		not_null<CheckView*> view,
		rpl::lifetime &lifetime) {
	struct State {
		bool error = false;
		Ui::Animations::Simple errorAnimation;
	};
	const auto state = lifetime.make_state<State>();

	view->checkedChanges(
	) | rpl::filter([=](bool checked) {
		return checked;
	}) | rpl::on_next([=] {
		state->error = false;
		view->setUntoggledOverride(std::nullopt);
	}, lifetime);

	return [=] {
		const auto callback = [=] {
			const auto error = state->errorAnimation.value(
				state->error ? 1. : 0.);
			if (error == 0.) {
				view->setUntoggledOverride(std::nullopt);
			} else {
				const auto color = anim::color(
					st::defaultCheck.untoggledFg,
					st::boxTextFgError,
					error);
				view->setUntoggledOverride(color);
			}
		};
		state->error = true;
		state->errorAnimation.stop();
		state->errorAnimation.start(
			callback,
			0.,
			1.,
			st::defaultCheck.duration);
	};
}

RoundCheckView::RoundCheckView(
	const style::Check &st,
	bool checked,
	Fn<void()> updateCallback)
: AbstractCheckView(st.duration, checked, std::move(updateCallback))
, _st(&st) {
}

QSize RoundCheckView::getSize() const {
	return QSize(_st->diameter, _st->diameter);
}

void RoundCheckView::setStyle(const style::Check &st) {
	_st = &st;
}

void RoundCheckView::paint(QPainter &p, int left, int top, int outerWidth) {
	auto toggled = currentAnimationValue();
	auto pen = _untoggledOverride
		? anim::pen(*_untoggledOverride, _st->toggledFg, toggled)
		: anim::pen(_st->untoggledFg, _st->toggledFg, toggled);
	pen.setWidth(_st->thickness);
	p.setPen(pen);
	p.setBrush(anim::brush(
		_st->bg,
		(_untoggledOverride
			? anim::color(*_untoggledOverride, _st->toggledFg, toggled)
			: anim::color(_st->untoggledFg, _st->toggledFg, toggled)),
		toggled));

	{
		PainterHighQualityEnabler hq(p);
		const auto remove = _st->thickness / 2.;
		p.drawEllipse(style::rtlrect(
			QRectF(left, top, _st->diameter, _st->diameter).marginsRemoved(
				QMarginsF(remove, remove, remove, remove)), outerWidth));
	}

	if (toggled > 0) {
		_st->icon.paint(p, QPoint(left, top), outerWidth);
	}
}

QSize RoundCheckView::rippleSize() const {
	return getSize()
		+ 2 * QSize(_st->rippleAreaPadding, _st->rippleAreaPadding);
}

QImage RoundCheckView::prepareRippleMask() const {
	return RippleAnimation::EllipseMask(rippleSize());
}

bool RoundCheckView::checkRippleStartPosition(QPoint position) const {
	return QRect(QPoint(0, 0), rippleSize()).contains(position);
}

void RoundCheckView::setUntoggledOverride(
		std::optional<QColor> untoggledOverride) {
	_untoggledOverride = untoggledOverride;
	update();
}

RadioView::RadioView(
	const style::Radio &st,
	bool checked,
	Fn<void()> updateCallback)
: AbstractCheckView(st.duration, checked, std::move(updateCallback))
, _st(&st) {
}

QSize RadioView::getSize() const {
	return QSize(_st->diameter, _st->diameter);
}

void RadioView::setStyle(const style::Radio &st) {
	_st = &st;
}

void RadioView::paint(QPainter &p, int left, int top, int outerWidth) {
	// nanoGram: Material 3 radio button.
	const auto rect = QRectF(style::rtlrect(
		left,
		top,
		_st->diameter,
		_st->diameter,
		outerWidth));
	Material::PaintRadio(
		p,
		rect,
		{ .toggled = currentAnimationValue() },
		_untoggledOverride.value_or(_st->untoggledFg->c),
		_toggledOverride.value_or(_st->toggledFg->c));
}

QSize RadioView::rippleSize() const {
	return getSize() + 2 * QSize(_st->rippleAreaPadding, _st->rippleAreaPadding);
}

QImage RadioView::prepareRippleMask() const {
	return RippleAnimation::EllipseMask(rippleSize());
}

bool RadioView::checkRippleStartPosition(QPoint position) const {
	return QRect(QPoint(0, 0), rippleSize()).contains(position);
}

void RadioView::setToggledOverride(std::optional<QColor> toggledOverride) {
	_toggledOverride = toggledOverride;
	update();
}

void RadioView::setUntoggledOverride(
		std::optional<QColor> untoggledOverride) {
	_untoggledOverride = untoggledOverride;
	update();
}

Checkbox::Checkbox(
	QWidget *parent,
	const QString &text,
	bool checked,
	const style::Checkbox &st,
	const style::Check &checkSt)
: Checkbox(
	parent,
	rpl::single(text) | rpl::map(TextWithEntities::Simple),
	st,
	std::make_unique<CheckView>(
		checkSt,
		checked)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	const TextWithEntities &text,
	bool checked,
	const style::Checkbox &st,
	const style::Check &checkSt)
: Checkbox(
	parent,
	rpl::single(text),
	st,
	std::make_unique<CheckView>(
		checkSt,
		checked)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	const QString &text,
	bool checked,
	const style::Checkbox &st,
	const style::Toggle &toggleSt)
: Checkbox(
	parent,
	rpl::single(text) | rpl::map(TextWithEntities::Simple),
	st,
	std::make_unique<ToggleView>(
		toggleSt,
		checked)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	rpl::producer<QString> &&text,
	bool checked,
	const style::Checkbox &st,
	const style::Check &checkSt)
: Checkbox(
	parent,
	std::move(text) | rpl::map(TextWithEntities::Simple),
	st,
	std::make_unique<CheckView>(
		checkSt,
		checked)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	rpl::producer<QString> &&text,
	bool checked,
	const style::Checkbox &st,
	const style::Toggle &toggleSt)
: Checkbox(
	parent,
	std::move(text) | rpl::map(TextWithEntities::Simple),
	st,
	std::make_unique<ToggleView>(
		toggleSt,
		checked)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	const QString &text,
	const style::Checkbox &st,
	std::unique_ptr<AbstractCheckView> check)
: Checkbox(
	parent,
	rpl::single(text) | rpl::map(TextWithEntities::Simple),
	st,
	std::move(check)) {
}

Checkbox::Checkbox(
	QWidget *parent,
	rpl::producer<TextWithEntities> &&text,
	const style::Checkbox &st,
	std::unique_ptr<AbstractCheckView> check)
: RippleButton(parent, st.ripple)
, _st(st)
, _check(std::move(check))
, _text(
		_st.style,
		QString(),
		kDefaultTextOptions,
		_st.style.font->elidew) {
	_check->setUpdateCallback([=] { update(); });
	resizeToText();
	setCursor(style::cur_pointer);
	std::move(
		text
	) | rpl::on_next([=](const TextWithEntities &value) {
		setMarkedText(value);
	}, lifetime());
}

int Checkbox::countTextMinWidth() const {
	const auto leftSkip = _st.checkPosition.x()
		+ checkRect().width()
		+ _st.textPosition.x();
	return (_st.width > 0)
		? std::max(_st.width - leftSkip, 1)
		: kQFixedMax;
}

QRect Checkbox::checkRect() const {
	auto size = _check->getSize();
	return QRect({
		(_checkAlignment & Qt::AlignHCenter)
			? (width() - size.width()) / 2
			: (_checkAlignment & Qt::AlignRight)
				? (width() - _st.checkPosition.x() - size.width())
				: _st.checkPosition.x(),
		(_checkAlignment & Qt::AlignVCenter)
			? (height() - size.height()) / 2
			: (_checkAlignment & Qt::AlignBottom)
				? (height() - _st.checkPosition.y() - size.height())
				: _st.checkPosition.y()
	}, size);
}

void Checkbox::setText(const QString &text) {
	setMarkedText({ text });
}

void Checkbox::setMarkedText(const TextWithEntities &text) {
	_text.setMarkedText(_st.style, text);
	accessibilityNameChanged();
	resizeToText();
	setMouseTracking(_text.hasLinks());
	update();
}

void Checkbox::setCheckAlignment(style::align alignment) {
	if (_checkAlignment != alignment) {
		_checkAlignment = alignment;
		resizeToText();
		update();
	}
}

void Checkbox::setAllowTextLines(int lines) {
	_allowTextLines = lines;
	resizeToText();
	update();
}

void Checkbox::setTextBreakEverywhere(bool allow) {
	_textBreakEverywhere = allow;
}

void Checkbox::setLink(uint16 index, const ClickHandlerPtr &lnk) {
	_text.setLink(index, lnk);
}

void Checkbox::setLinksTrusted() {
	static const auto TrustedLinksFilter = [](
			const ClickHandlerPtr &link,
			Qt::MouseButton button) {
		if (const auto url = dynamic_cast<UrlClickHandler*>(link.get())) {
			url->UrlClickHandler::onClick({ button });
			return false;
		}
		return true;
	};
	setClickHandlerFilter(TrustedLinksFilter);
}

void Checkbox::setClickHandlerFilter(ClickHandlerFilter &&filter) {
	_clickHandlerFilter = std::move(filter);
}

bool Checkbox::checked() const {
	return _check->checked();
}

rpl::producer<bool> Checkbox::checkedChanges() const {
	return _checkedChanges.events();
}

rpl::producer<bool> Checkbox::checkedValue() const {
	return _checkedChanges.events_starting_with(checked());
}

void Checkbox::resizeToText() {
	updateNaturalWidth();
	resizeToWidth(width(), true);
}

void Checkbox::setChecked(bool checked, NotifyAboutChange notify) {
	if (_check->checked() != checked) {
		_check->setChecked(checked, anim::type::normal);
		accessibilityStateChanged({ .checked = true });
		if (notify == NotifyAboutChange::Notify) {
			_checkedChanges.fire_copy(checked);
		}
	}
}

void Checkbox::finishAnimating() {
	_check->finishAnimating();
}

void Checkbox::updateNaturalWidth() {
	setNaturalWidth([&] {
		if (_st.width > 0) {
			return _st.width;
		}
		auto result = _st.checkPosition.x() + _check->getSize().width();
		if (!_text.isEmpty()) {
			result += _st.textPosition.x() + _text.maxWidth();
		}
		return result - _st.width;
	}());
}

void Checkbox::paintEvent(QPaintEvent *e) {
	Painter p(this);

	auto check = checkRect();
	auto active = _check->currentAnimationValue();
	if (isDisabled()) {
		p.setOpacity(_st.disabledOpacity);
	} else {
		auto color = anim::color(_st.rippleBg, _st.rippleBgActive, active);
		paintRipple(p, check.topLeft() + _st.rippleAreaPosition, &color);
	}

	auto realCheckRect = myrtlrect(check);
	if (realCheckRect.intersects(e->rect())) {
		if (isDisabled()) {
			p.drawPixmapLeft(check.left(), check.top(), width(), _checkCache);
		} else {
			_check->paint(p, check.left(), check.top(), width());
		}
	}
	if (realCheckRect.contains(e->rect()) || _text.isEmpty()) {
		return;
	}

	const auto alignLeft = (_checkAlignment & Qt::AlignLeft);
	const auto alignRight = (_checkAlignment & Qt::AlignRight);
	const auto centered = ((_checkAlignment & Qt::AlignHCenter) != 0);
	const auto textSkip = _st.checkPosition.x()
		+ check.width()
		+ _st.textPosition.x();
	const auto availableTextWidth = centered
		? std::max(width() - _st.margin.left() - _st.margin.right(), 1)
		: std::max(width() - textSkip, 1);
	const auto textTop = _st.margin.top() + _st.textPosition.y();

	p.setPen(anim::pen(_st.textFg, _st.textFgActive, active));
	if (alignLeft) {
		if (!_allowTextLines) {
			_text.drawLeft(
				p,
				textSkip,
				textTop,
				availableTextWidth,
				width());
		} else {
			_text.drawLeftElided(
				p,
				textSkip,
				textTop,
				availableTextWidth,
				width(),
				_allowTextLines,
				style::al_left,
				0,
				-1,
				0,
				_textBreakEverywhere);
		}
	} else if (alignRight) {
		if (!_allowTextLines) {
			_text.drawRight(
				p,
				textSkip,
				textTop,
				availableTextWidth,
				width());
		} else {
			_text.drawRightElided(
				p,
				textSkip,
				textTop,
				availableTextWidth,
				width(),
				_allowTextLines,
				style::al_left,
				0,
				-1,
				0,
				_textBreakEverywhere);
		}
	} else if (!_allowTextLines
		|| (_text.countHeight(availableTextWidth)
			< (_allowTextLines + 1) * _st.style.font->height)) {
		_text.drawLeft(
			p,
			_st.margin.left(),
			textTop,
			width() - _st.margin.left() - _st.margin.right(),
			width(),
			style::al_top);
	} else {
		_text.drawLeftElided(
			p,
			_st.margin.left(),
			textTop,
			width() - _st.margin.left() - _st.margin.right(),
			width(),
			_allowTextLines,
			style::al_top,
			0,
			-1,
			0,
			_textBreakEverywhere);
	}
}

void Checkbox::mousePressEvent(QMouseEvent *e) {
	RippleButton::mousePressEvent(e);
	mouseMoveEvent(e);
	ClickHandler::pressed();
}

void Checkbox::mouseMoveEvent(QMouseEvent *e) {
	RippleButton::mouseMoveEvent(e);
	const auto state = getTextState(e->pos());
	if (state.link != ClickHandler::getActive()) {
		ClickHandler::setActive(state.link, this);
		update();
	}
}

void Checkbox::mouseReleaseEvent(QMouseEvent *e) {
	const auto weak = base::make_weak(this);
	if (auto activated = _activatingHandler = ClickHandler::unpressed()) {
		// _clickHandlerFilter may delete `this`. In that case we don't want
		// to try to show a context menu or smth like that.
		const auto button = e->button();
		crl::on_main(this, [=] {
			const auto guard = window();
			if (!_clickHandlerFilter
				|| _clickHandlerFilter(activated, button)) {
				ActivateClickHandler(guard, activated, button);
			}
		});
	}
	RippleButton::mouseReleaseEvent(e);
	if (weak) {
		_activatingHandler = nullptr;
	}
}

void Checkbox::leaveEventHook(QEvent *e) {
	RippleButton::leaveEventHook(e);
	ClickHandler::clearActive(this);
}

Text::StateResult Checkbox::getTextState(const QPoint &m) const {
	if (!(_checkAlignment & Qt::AlignLeft)) {
		return {};
	}
	const auto check = checkRect();
	const auto textSkip = _st.checkPosition.x()
		+ check.width()
		+ _st.textPosition.x();
	const auto availableTextWidth = std::max(width() - textSkip, 1);
	const auto textTop = _st.margin.top() + _st.textPosition.y();
	auto request = Ui::Text::StateRequestElided();
	request.lines = _allowTextLines;
	return !_allowTextLines
		? _text.getState(
			m - QPoint(textSkip, textTop),
			availableTextWidth,
			{})
		: _text.getStateElidedLeft(
			m - QPoint(textSkip, textTop),
			availableTextWidth,
			width(),
			request);
}

QPixmap Checkbox::grabCheckCache() const {
	auto checkSize = _check->getSize();
	auto image = QImage(
		checkSize * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	image.setDevicePixelRatio(style::DevicePixelRatio());
	{
		Painter p(&image);
		_check->paint(p, 0, 0, checkSize.width());
	}
	return PixmapFromImage(std::move(image));
}

void Checkbox::onStateChanged(State was, StateChangeSource source) {
	RippleButton::onStateChanged(was, source);

	if (isDisabled() && !(was & StateFlag::Disabled)) {
		setCursor(style::cur_default);
		finishAnimating();
		_checkCache = grabCheckCache();
	} else if (!isDisabled() && (was & StateFlag::Disabled)) {
		setCursor(style::cur_pointer);
		_checkCache = QPixmap();
	}

	auto now = state();
	if (!isDisabled() && (was & StateFlag::Over) && (now & StateFlag::Over)) {
		if ((was & StateFlag::Down) && !(now & StateFlag::Down)) {
			handlePress();
		}
	}
}

void Checkbox::handlePress() {
	if (!_activatingHandler) {
		setChecked(!checked());
	}
}

int Checkbox::resizeGetHeight(int newWidth) {
	const auto result = _check->getSize().height();
	const auto centered = ((_checkAlignment & Qt::AlignHCenter) != 0);
	if (!centered && _allowTextLines == 1) {
		return result;
	}
	const auto textSkip = _st.checkPosition.x()
		+ checkRect().width()
		+ _st.textPosition.x();
	const auto fullWidth = _st.margin.left() + newWidth + _st.margin.right();
	const auto availableTextWidth = centered
		? std::max(newWidth, 1)
		: std::max(fullWidth - textSkip, 1);
	const auto textHeight = _text.countHeight(availableTextWidth);
	const auto textBottom = _st.textPosition.y()
		+ (_allowTextLines
			? std::min(textHeight, _allowTextLines * _st.style.font->height)
			: textHeight);
	return std::max(result, textBottom);
}

QImage Checkbox::prepareRippleMask() const {
	return _check->prepareRippleMask();
}

QPoint Checkbox::prepareRippleStartPosition() const {
	if (isDisabled()) {
		return DisabledRippleStartPosition();
	}
	auto position = myrtlpoint(mapFromGlobal(QCursor::pos()))
		- checkRect().topLeft()
		- _st.rippleAreaPosition;
	return _check->checkRippleStartPosition(position)
		? position
		: DisabledRippleStartPosition();
}

void RadiobuttonGroup::setValue(int value) {
	if (_hasValue && _value == value) {
		return;
	}
	_hasValue = true;
	_value = value;
	for (const auto &button : _buttons) {
		button->handleNewGroupValue(_value);
	}
	const auto guard = weak_from_this();
	_changes.fire_copy(value);
	if (guard.lock()) {
		if (const auto callback = _changedCallback) {
			callback(_value);
		}
	}
}

void RadiobuttonGroup::registerButton(not_null<Radiobutton*> button) {
	if (!base::contains(_buttons, button)) {
		_buttons.push_back(button);
	}
}

void RadiobuttonGroup::unregisterButton(not_null<Radiobutton*> button) {
	_buttons.erase(ranges::remove(_buttons, button), _buttons.end());
}

Radiobutton::Radiobutton(
	QWidget *parent,
	const std::shared_ptr<RadiobuttonGroup> &group,
	int value,
	const QString &text,
	const style::Checkbox &st,
	const style::Radio &radioSt)
: Radiobutton(
	parent,
	group,
	value,
	text,
	st,
	std::make_unique<RadioView>(
		radioSt,
		(group->hasValue() && group->current() == value))) {
}

Radiobutton::Radiobutton(
	QWidget *parent,
	const std::shared_ptr<RadiobuttonGroup> &group,
	int value,
	const QString &text,
	const style::Checkbox &st,
	std::unique_ptr<AbstractCheckView> check)
: Checkbox(
	parent,
	text,
	st,
	std::move(check))
, _group(group)
, _value(value) {
	using namespace rpl::mappers;

	checkbox()->setChecked(group->hasValue() && group->current() == value);
	_group->registerButton(this);
	checkbox()->checkedChanges(
	) | rpl::filter(
		_1
	) | rpl::on_next([=] {
		_group->setValue(_value);
	}, lifetime());

	trackScreenReaderState();
}

void Radiobutton::trackScreenReaderState() {
	if (checkbox()->checked() && Ui::ScreenReaderModeActive()) {
		for (const auto &button : _group->_buttons) {
			if (button != this) {
				button->setFocusPolicy(Qt::NoFocus);
			}
		}
	}

	auto maybeValue = _group->value() | rpl::map([=](int v) {
		return std::make_optional(v);
	});
	rpl::combine(
		Ui::ScreenReaderModeActiveValue(),
		(_group->hasValue()
			? (std::move(maybeValue) | rpl::type_erased)
			: rpl::single(
				std::optional<int>()
			) | rpl::then(std::move(maybeValue)))
	) | rpl::map([=](bool screenReaderActive, std::optional<int> value) {
		if (!screenReaderActive || !value.has_value()) {
			return Qt::NoFocus;
		} else if (value == _value) {
			return Qt::StrongFocus;
		}
		for (const auto &button : _group->_buttons) {
			if (button->_value == value) {
				return Qt::NoFocus;
			}
		}
		return Qt::StrongFocus;
	}) | rpl::on_next([=](Qt::FocusPolicy value) {
		if (focusPolicy() != value) {
			setFocusPolicy(value);
		}
	}, lifetime());
}

void Radiobutton::handleNewGroupValue(int value) {
	auto checked = (value == _value);
	if (checkbox()->checked() != checked) {
		checkbox()->setChecked(
			checked,
			Ui::Checkbox::NotifyAboutChange::DontNotify);
	}
}

void Radiobutton::handlePress() {
	if (!checkbox()->checked()) {
		checkbox()->setChecked(true);
	}
}

void Radiobutton::keyPressEvent(QKeyEvent *e) {
	const auto key = e->key();
	const auto vertical = (key == Qt::Key_Up || key == Qt::Key_Down);
	const auto horizontal = (key == Qt::Key_Left || key == Qt::Key_Right);

	if (!vertical && !horizontal) {
		return Checkbox::keyPressEvent(e);
	}

	const auto &buttons = _group->_buttons;
	if (buttons.size() < 2) {
		e->ignore();
		return;
	}

	const auto i = ranges::find(buttons, not_null(this));
	if (i == end(buttons)) {
		e->ignore();
		return;
	}

	const auto currentIndex = std::distance(begin(buttons), i);
	const auto neighbor = (currentIndex > 0)
		? buttons[currentIndex - 1]
		: buttons[currentIndex + 1];

	const auto deltaY = std::abs(neighbor->y() - y());
	const auto deltaX = std::abs(neighbor->x() - x());
	const auto orientation = (deltaY > deltaX)
		? Qt::Vertical
		: Qt::Horizontal;

	if ((orientation == Qt::Vertical && !vertical)
		|| (orientation == Qt::Horizontal && !horizontal)) {
		e->ignore();
		return;
	}

	const auto step = (key == Qt::Key_Down || key == Qt::Key_Right) ? 1 : -1;
	const auto nextIndex = currentIndex + step;

	if (nextIndex >= 0 && nextIndex < buttons.size()) {
		const auto nextButton = buttons[nextIndex];
		const auto weak = base::make_weak(nextButton);
		_group->setValue(nextButton->_value);
		if (const auto strong = weak.get()) {
			strong->setFocus(Qt::OtherFocusReason);
		}
	}
}

Radiobutton::~Radiobutton() {
	_group->unregisterButton(this);
}

AccessibilityState Checkbox::accessibilityState() const {
	return { .checkable = true, .checked = checked() };
}

void Checkbox::accessibilityDoAction(const QString &name) {
	if (name == QAccessibleActionInterface::pressAction()) {
		if (!isDisabled()) {
			handlePress();
		}
	}
}

bool Checkbox::isSubmitEvent(not_null<QKeyEvent*> e) const {
	return !e->isAutoRepeat()
		&& (e->key() == Qt::Key_Space
			|| e->key() == Qt::Key_Return
			|| e->key() == Qt::Key_Enter);
}

void Checkbox::keyPressEvent(QKeyEvent *e) {
	if (!isSubmitEvent(e)) {
		RippleButton::keyPressEvent(e);
	}
}

void Checkbox::keyReleaseEvent(QKeyEvent *e) {
	if (isSubmitEvent(e)) {
		handlePress();
	} else {
		RippleButton::keyReleaseEvent(e);
	}
}

namespace Material {
namespace {

// Tokens from the Material 3 spec, in px at 100% scale.
constexpr auto kTrackOutline = 2.; // SwitchTokens.TrackOutlineWidth
constexpr auto kHoverOpacity = 0.08; // md.sys.state.hover
constexpr auto kPressedOpacity = 0.10; // md.sys.state.pressed
constexpr auto kDisabledOpacity = 0.38;
constexpr auto kStateLayer = 40.; // StateLayerSize of all three controls
constexpr auto kCheckbox = 18.; // CheckboxTokens.ContainerSize
constexpr auto kCheckboxRadius = 2.;
constexpr auto kCheckboxOutline = 2.; // UnselectedOutlineWidth
constexpr auto kRadio = 20.; // RadioButtonTokens.IconSize
constexpr auto kRadioOutline = 2.;
constexpr auto kRadioDot = 10.;

[[nodiscard]] float64 Px(float64 value) {
	return style::ConvertScaleExact(value);
}

void PaintStateLayer(
		QPainter &p,
		QPointF center,
		float64 maxRadius,
		const ControlState &state,
		QColor color) {
	if (!state.hovered && !state.pressed) {
		return;
	}
	color.setAlphaF(state.pressed ? kPressedOpacity : kHoverOpacity);
	const auto radius = std::min(Px(kStateLayer) / 2., maxRadius);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawEllipse(center, radius, radius);
}

void PaintCheck(QPainter &p, QPointF center, float64 size, QColor color) {
	auto check = QPainterPath();
	const auto l = center.x() - size / 2.;
	const auto t = center.y() - size / 2.;
	check.moveTo(l + size * 0.20, t + size * 0.52);
	check.lineTo(l + size * 0.41, t + size * 0.72);
	check.lineTo(l + size * 0.80, t + size * 0.30);
	auto pen = QPen(color);
	pen.setWidthF(Px(2.));
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawPath(check);
}

} // namespace

QColor Mix(QColor a, QColor b, float64 ratio) {
	const auto r = std::clamp(ratio, 0., 1.);
	return QColor::fromRgbF(
		a.redF() * (1. - r) + b.redF() * r,
		a.greenF() * (1. - r) + b.greenF() * r,
		a.blueF() * (1. - r) + b.blueF() * r,
		a.alphaF() * (1. - r) + b.alphaF() * r);
}

bool DarkSurface() {
	return st::windowBg->c.lightnessF() < 0.5;
}

// Neutral roles tinted by the primary color, as in the M3 tonal palettes.
QColor Neutral(float64 towardsFg) {
	const auto tinted = Mix(st::windowBg->c, st::windowBgActive->c, 0.04);
	return Mix(tinted, st::windowFg->c, towardsFg);
}

QColor Outline() { // md.sys.color.outline
	return Mix(st::windowBg->c, st::windowFg->c, 0.5);
}

namespace {

// nanoGram: the switch of iOS 26, a wide glass drop on a capsule.
void PaintGlassSwitch(QPainter &p, QRectF rect, const ControlState &state) {
	const auto dark = DarkSurface();
	const auto height = std::min(rect.height() * 0.78, rect.width() * 0.46);
	const auto width = std::min(rect.width(), height * 2.2);
	const auto track = QRectF(
		rect.right() + 1. - width,
		rect.center().y() - height / 2.,
		width,
		height);
	const auto off = dark ? QColor(255, 255, 255, 44) : QColor(120, 120, 128, 56);
	const auto toggled = state.toggled;

	PainterHighQualityEnabler hq(p);
	p.save();
	if (state.disabled) {
		p.setOpacity(p.opacity() * 0.45);
	}
	p.setPen(Qt::NoPen);
	p.setBrush(Mix(off, st::windowBgActive->c, toggled));
	p.drawRoundedRect(track, height / 2., height / 2.);

	const auto skip = height * 0.08;
	const auto knobHeight = height - 2. * skip;
	const auto knobWidth = knobHeight * (state.pressed ? 1.7 : 1.45);
	const auto knob = QRectF(
		track.x() + skip + (width - 2. * skip - knobWidth) * toggled,
		track.y() + skip,
		knobWidth,
		knobHeight);
	const auto radius = knobHeight / 2.;
	p.setBrush(QColor(0, 0, 0, 14));
	p.drawRoundedRect(knob.adjusted(-0.7, 0.2, 0.7, 1.6), radius, radius);
	p.setBrush(QColor(255, 255, 255, state.pressed ? 205 : 255));
	p.drawRoundedRect(knob, radius, radius);
	p.restore();
}

// A round check mark like in the lists of iOS.
void PaintGlassCheck(
		QPainter &p,
		QRectF rect,
		const ControlState &state,
		QColor untoggled,
		QColor toggled) {
	const auto size = std::min({ Px(20.), rect.width(), rect.height() });
	const auto center = rect.center();
	PainterHighQualityEnabler hq(p);
	p.save();
	if (state.disabled) {
		p.setOpacity(p.opacity() * 0.45);
	}
	untoggled.setAlphaF(untoggled.alphaF() * 0.6);
	p.setPen(QPen(untoggled, Px(1.5)));
	p.setBrush(Qt::NoBrush);
	const auto outer = (size - Px(1.5)) / 2.;
	p.drawEllipse(center, outer, outer);
	if (state.toggled > 0.) {
		const auto radius = size / 2. * state.toggled;
		p.setPen(Qt::NoPen);
		p.setBrush(toggled);
		p.drawEllipse(center, radius, radius);
		p.setOpacity(p.opacity() * state.toggled);
		PaintCheck(p, center, size * 0.8, st::windowFgActive->c);
	}
	p.restore();
}

} // namespace

void PaintSwitch(QPainter &p, QRectF track, const ControlState &state) {
	if (Cupertino::Enabled()) {
		PaintGlassSwitch(p, track, state);
		return;
	}
	const auto toggled = state.toggled;
	const auto primary = st::windowBgActive->c;
	const auto onPrimary = st::windowFgActive->c;
	const auto outline = Outline();
	// Track off: surface-container-highest.
	const auto trackOff = Neutral(DarkSurface() ? 0.16 : 0.10);

	PainterHighQualityEnabler hq(p);
	p.save();
	if (state.disabled) {
		p.setOpacity(p.opacity() * kDisabledOpacity);
	}
	const auto radius = track.height() / 2.;
	const auto scale = track.height() / 32.; // proportions of 52x32

	p.setPen(Qt::NoPen);
	p.setBrush(Mix(trackOff, primary, toggled));
	p.drawRoundedRect(track, radius, radius);
	if (toggled < 1.) {
		const auto line = std::max(Px(kTrackOutline) * std::min(scale, 1.), 1.);
		auto pen = QPen(Mix(outline, primary, toggled));
		pen.setWidthF(line);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		const auto half = line / 2.;
		p.drawRoundedRect(
			track.adjusted(half, half, -half, -half),
			radius - half,
			radius - half);
	}

	// Handle: 16 off, 24 on, 28 pressed (of a 32 high track).
	const auto size = scale * (state.pressed ? 28. : (16. + 8. * toggled));
	const auto centerOff = track.left() + radius;
	const auto centerOn = track.right() - radius;
	const auto center = QPointF(
		centerOff + (centerOn - centerOff) * toggled,
		track.center().y());
	auto handle = Mix(outline, onPrimary, toggled);
	if (state.hovered) {
		handle = (toggled > 0.5)
			? Mix(onPrimary, primary, 0.12) // primary-container
			: Mix(outline, st::windowFg->c, 0.25); // on-surface-variant
	}
	PaintStateLayer(
		p,
		center,
		track.height() * 0.625,
		state,
		(toggled > 0.5) ? primary : st::windowFg->c);
	p.setPen(Qt::NoPen);
	p.setBrush(handle);
	p.drawEllipse(center, size / 2., size / 2.);

	// Selected icon: a check in on-primary-container, 16 of 32.
	if (toggled > 0. && scale >= 0.55) {
		p.setOpacity(p.opacity() * toggled);
		PaintCheck(
			p,
			center,
			16. * scale,
			Mix(primary, st::windowFg->c, DarkSurface() ? 0. : 0.35));
	}
	p.restore();
}

void PaintCheckbox(
		QPainter &p,
		QRectF rect,
		const ControlState &state,
		std::optional<QColor> untoggled) {
	if (Cupertino::Enabled()) {
		PaintGlassCheck(
			p,
			rect,
			state,
			untoggled.value_or(Outline()),
			st::windowBgActive->c);
		return;
	}
	const auto toggled = state.toggled;
	const auto primary = st::windowBgActive->c;
	const auto off = untoggled.value_or(
		Mix(Outline(), st::windowFg->c, 0.25)); // on-surface-variant
	const auto size = std::min({ Px(kCheckbox), rect.width(), rect.height() });
	const auto center = rect.center();
	const auto box = QRectF(
		center.x() - size / 2.,
		center.y() - size / 2.,
		size,
		size);

	PainterHighQualityEnabler hq(p);
	p.save();
	if (state.disabled) {
		p.setOpacity(p.opacity() * kDisabledOpacity);
	}
	PaintStateLayer(
		p,
		center,
		rect.width(),
		state,
		(toggled > 0.5) ? primary : st::windowFg->c);
	const auto radius = Px(kCheckboxRadius);
	if (toggled > 0.) {
		p.setPen(Qt::NoPen);
		p.setBrush(Mix(off, primary, toggled));
		p.drawRoundedRect(box, radius, radius);
	}
	if (toggled < 1.) {
		const auto line = Px(kCheckboxOutline);
		auto pen = QPen(Mix(off, primary, toggled));
		pen.setWidthF(line);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		const auto half = line / 2.;
		p.drawRoundedRect(
			box.adjusted(half, half, -half, -half),
			std::max(radius - half, 0.),
			std::max(radius - half, 0.));
	}
	if (toggled > 0.) {
		p.setOpacity(p.opacity() * toggled);
		PaintCheck(p, center, size, st::windowFgActive->c);
	}
	p.restore();
}

void PaintRadio(
		QPainter &p,
		QRectF rect,
		const ControlState &state,
		QColor untoggled,
		QColor toggled) {
	if (Cupertino::Enabled()) {
		PaintGlassCheck(p, rect, state, untoggled, toggled);
		return;
	}
	const auto size = std::min({ Px(kRadio), rect.width(), rect.height() });
	const auto center = rect.center();
	const auto color = Mix(untoggled, toggled, state.toggled);

	PainterHighQualityEnabler hq(p);
	p.save();
	if (state.disabled) {
		p.setOpacity(p.opacity() * kDisabledOpacity);
	}
	PaintStateLayer(
		p,
		center,
		rect.width(),
		state,
		(state.toggled > 0.5) ? toggled : st::windowFg->c);
	const auto line = Px(kRadioOutline);
	auto pen = QPen(color);
	pen.setWidthF(line);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	const auto ring = (size - line) / 2.;
	p.drawEllipse(center, ring, ring);
	if (state.toggled > 0.) {
		const auto dot = (size * kRadioDot / kRadio) / 2. * state.toggled;
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(center, dot, dot);
	}
	p.restore();
}

} // namespace Material

} // namespace Ui

