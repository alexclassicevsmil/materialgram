#pragma once

#include <rpl/producer.h>

namespace Ui {

enum class GlassSetting {
	Blur,
	Saturation,
	Density,
	Noise,
	Outline,
	Snow,
};

struct GlassRange {
	int min = 0;
	int max = 100;
	int standard = 0;
};

[[nodiscard]] GlassRange GlassRangeOf(GlassSetting setting);
[[nodiscard]] int GlassValue(GlassSetting setting);
void SetGlassValue(GlassSetting setting, int value);

// Changes every time any glass setting is changed.
[[nodiscard]] int GlassRevision();

// Roundness of all corners in percent, applied after restart.
[[nodiscard]] int CornerRadiusPercent();
void SetCornerRadiusPercent(int value);

} // namespace Ui
