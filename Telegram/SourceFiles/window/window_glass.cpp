/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "window/window_glass.h"

#include "core/application.h"
#include "mainwidget.h"
#include "mainwindow.h"
#include "ui/chat/chat_theme.h"
#include "ui/chat/message_bubble.h"
#include "ui/glass_hook.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtGui/QPainter>

namespace Window {
namespace {

bool FillGlass(
		QPainter &p,
		not_null<const QWidget*> widget,
		const QRect &rect,
		const QColor &tint) {
	const auto window = Core::App().activePrimaryWindow();
	const auto controller = window ? window->sessionController() : nullptr;
	if (!controller || !controller->widget()->sessionContent()) {
		return false;
	}
	const auto glass = controller->currentChatTheme()->glass();
	if (!glass) {
		return false;
	}
	const auto content = controller->content();
	const auto origin = content->mapFromGlobal(
		widget->mapToGlobal(QPoint()));
	Ui::PaintGlass(
		p,
		glass,
		QRect(
			-origin.x(),
			content->backgroundFromY() - origin.y(),
			content->width(),
			content->height()),
		rect,
		tint);
	return true;
}

void OutlineGlass(
		QPainter &p,
		const QRect &rect,
		int radius,
		const QColor &bg) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(Ui::GlassOutline(bg), 1.));
	p.drawRoundedRect(
		QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5),
		radius,
		radius);
	p.restore();
}

} // namespace

void InstallGlassHooks() {
	static auto installed = false;
	if (installed) {
		return;
	}
	installed = true;
	Ui::SetGlassHooks({
		.fill = FillGlass,
		.outline = OutlineGlass,
	});
}

} // namespace Window
