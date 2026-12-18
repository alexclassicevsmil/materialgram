#include "ui/chat/glass_settings.h"

#include "base/options.h"
#include "base/assertion.h"

#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

namespace Ui {
namespace {

base::options::option<int> BlurOption({
	.id = "glass-blur",
	.name = "Glass blur",
	.defaultValue = 20,
});
base::options::option<int> SaturationOption({
	.id = "glass-saturation",
	.name = "Glass saturation",
	.defaultValue = 300,
});
base::options::option<int> DensityOption({
	.id = "glass-density",
	.name = "Glass density",
	.defaultValue = 70,
});
base::options::option<int> NoiseOption({
	.id = "glass-noise",
	.name = "Glass noise",
	.defaultValue = 20,
});
base::options::option<int> OutlineOption({
	.id = "glass-outline",
	.name = "Glass outline",
	.defaultValue = 80,
});
base::options::option<int> SnowOption({
	.id = "glass-snow-size",
	.name = "Snowflake size",
	.defaultValue = 60,
});

int g_revision = 1;

[[nodiscard]] base::options::option<int> &OptionOf(GlassSetting setting) {
	switch (setting) {
	case GlassSetting::Blur: return BlurOption;
	case GlassSetting::Saturation: return SaturationOption;
	case GlassSetting::Density: return DensityOption;
	case GlassSetting::Noise: return NoiseOption;
	case GlassSetting::Outline: return OutlineOption;
	case GlassSetting::Snow: return SnowOption;
	}
	Unexpected("Glass setting.");
}

} // namespace

GlassRange GlassRangeOf(GlassSetting setting) {
	switch (setting) {
	case GlassSetting::Blur: return { 0, 40, 20 };
	case GlassSetting::Saturation: return { 100, 400, 300 };
	case GlassSetting::Density: return { 0, 100, 70 };
	case GlassSetting::Noise: return { 0, 100, 20 };
	case GlassSetting::Outline: return { 0, 100, 80 };
	case GlassSetting::Snow: return { 30, 150, 60 };
	}
	Unexpected("Glass setting.");
}

int GlassValue(GlassSetting setting) {
	const auto range = GlassRangeOf(setting);
	return std::clamp(OptionOf(setting).value(), range.min, range.max);
}

void SetGlassValue(GlassSetting setting, int value) {
	const auto range = GlassRangeOf(setting);
	value = std::clamp(value, range.min, range.max);
	if (OptionOf(setting).value() == value) {
		return;
	}
	OptionOf(setting).set(value);
	++g_revision;
	for (const auto widget : QApplication::topLevelWidgets()) {
		if (widget->isVisible()) {
			widget->update();
		}
	}
}

int GlassRevision() {
	return g_revision;
}

int CornerRadiusPercent() {
	return base::options::value<int>("ui-corner-radius");
}

void SetCornerRadiusPercent(int value) {
	base::options::lookup<int>("ui-corner-radius").set(
		std::clamp(value, 0, 200));
}

} // namespace Ui
