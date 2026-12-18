#pragma once

#include "ui/rp_widget.h"
#include "base/timer.h"

namespace Ui {

enum class Weather {
	None,
	Snow,
	Rain,
};

[[nodiscard]] Weather CurrentWeather();
void SetWeather(Weather value);

// Falling snow or rain between the wallpaper and the messages.
class WeatherWidget final : public RpWidget {
public:
	explicit WeatherWidget(QWidget *parent);

private:
	struct Particle {
		float64 x = 0.;
		float64 y = 0.;
		float64 depth = 0.;
		float64 phase = 0.;
	};

	void apply(Weather value);
	void ensureParticles();
	void tick();
	void paint();

	std::vector<Particle> _particles;
	base::Timer _timer;
	crl::time _last = 0;
	Weather _weather = Weather::None;
	bool _logged = false;

};

} // namespace Ui
