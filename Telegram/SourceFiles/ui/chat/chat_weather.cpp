#include "ui/chat/chat_weather.h"

#include "base/options.h"
#include "ui/chat/glass_settings.h"
#include "logs.h"
#include "base/random.h"
#include "styles/palette.h"

#include <QtGui/QPainter>

namespace Ui {
namespace {

constexpr auto kFrame = crl::time(42);

base::options::option<int> WeatherOption({
	.id = "chat-weather",
	.name = "Chat weather",
	.description = "Snow or rain over the chat wallpaper.",
});

[[nodiscard]] rpl::variable<int> &WeatherValue() {
	static auto result = rpl::variable<int>(WeatherOption.value());
	return result;
}

[[nodiscard]] float64 Random() {
	return base::RandomIndex(10000) / 10000.;
}

} // namespace

Weather CurrentWeather() {
	return Weather(WeatherValue().current());
}

void SetWeather(Weather value) {
	WeatherOption.set(int(value));
	WeatherValue() = int(value);
}

WeatherWidget::WeatherWidget(QWidget *parent)
: RpWidget(parent)
, _timer([=] { tick(); }) {
	setAttribute(Qt::WA_TransparentForMouseEvents);

	WeatherValue().value(
	) | rpl::on_next([=](int value) {
		apply(Weather(value));
	}, lifetime());

	paintRequest(
	) | rpl::on_next([=] {
		paint();
	}, lifetime());
}

void WeatherWidget::apply(Weather value) {
	_weather = value;
	_particles.clear();
	_last = 0;
	_logged = false;
	if (value == Weather::None) {
		_timer.cancel();
	} else {
		_timer.callEach(kFrame);
	}
	update();
}

void WeatherWidget::ensureParticles() {
	const auto snow = (_weather == Weather::Snow);
	const auto area = width() * height();
	const auto count = std::clamp(area / (snow ? 1600 : 2100), 60, 420);
	while (int(_particles.size()) < count) {
		_particles.push_back({ Random(), Random(), Random(), Random() * 6.28 });
	}
	_particles.resize(count);
}

void WeatherWidget::tick() {
	if (!_logged) {
		_logged = true;
		LOG(("Weather: kind %1, size %2x%3, visible %4, active %5."
			).arg(int(_weather)
			).arg(width()
			).arg(height()
			).arg(isVisible() ? 1 : 0
			).arg(window()->isActiveWindow() ? 1 : 0));
	}
	if (!isVisible() || width() <= 0 || height() <= 0) {
		_last = 0;
		return;
	}
	const auto first = _particles.empty();
	ensureParticles();
	if (window()->isMinimized() || !window()->isActiveWindow()) {
		// Stand still while nobody looks, to not heat the computer.
		_last = 0;
		if (first) {
			update();
		}
		return;
	}

	const auto snow = (_weather == Weather::Snow);
	const auto now = crl::now();
	const auto passed = _last
		? std::min(now - _last, crl::time(80))
		: kFrame;
	const auto dt = passed / 1000.;
	_last = now;

	for (auto &particle : _particles) {
		if (snow) {
			particle.y += dt * (0.03 + 0.07 * particle.depth);
			particle.phase += dt * 1.2;
		} else {
			particle.y += dt * (0.9 + 1.2 * particle.depth);
			particle.x -= dt * 0.12;
		}
		if (particle.y > 1. || particle.x < 0.) {
			particle.y = -0.03;
			particle.x = Random() * (snow ? 1. : 1.2);
		}
	}
	update();
}

void WeatherWidget::paint() {
	if (_weather == Weather::None) {
		return;
	}
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);

	const auto snow = (_weather == Weather::Snow);
	const auto dark = (st::windowBg->c.lightness() < 128);
	auto color = snow
		? (dark ? QColor(255, 255, 255) : QColor(130, 150, 185))
		: (dark ? QColor(190, 215, 255) : QColor(80, 110, 160));
	for (const auto &particle : _particles) {
		const auto depth = particle.depth;
		const auto y = particle.y * height();
		if (snow) {
			const auto x = particle.x * width()
				+ std::sin(particle.phase) * 6.;
			const auto radius = (1.6 + 2.6 * depth) * (GlassValue(GlassSetting::Snow) / 100.);
			color.setAlphaF(0.7 + 0.3 * depth);
			p.setPen(Qt::NoPen);
			p.setBrush(color);
			p.drawEllipse(QPointF(x, y), radius, radius);
		} else {
			const auto x = particle.x * width();
			color.setAlphaF(0.35 + 0.45 * depth);
			p.setPen(QPen(color, 0.6 + depth));
			p.drawLine(
				QPointF(x, y),
				QPointF(x - 2. * depth, y + 10. + 14. * depth));
		}
	}
}

} // namespace Ui
