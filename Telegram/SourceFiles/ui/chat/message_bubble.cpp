/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/message_bubble.h"

#include "ui/cached_round_corners.h"
#include "ui/image/image_prepare.h"
#include "ui/chat/chat_style.h"
#include "ui/chat/glass_settings.h"
#include "ui/chat/torn_edge.h"
#include "styles/style_chat.h"
#include "styles/style_chat_style.h"
#include "styles/style_basic.h"

#include <QtGui/QPainterPath>

namespace Ui {

[[nodiscard]] QColor GlassOutline(const QColor &background);

namespace {

using Corner = BubbleCornerRounding;

constexpr auto kNoiseSide = 128;
constexpr auto kNoiseMaxAlpha = 20;

[[nodiscard]] double GlassAlpha() {
	return GlassValue(GlassSetting::Density) / 100.;
}

[[nodiscard]] double GlassNoiseOpacity() {
	return GlassValue(GlassSetting::Noise) / 100.;
}

// Fine grain over the glass, tiled. Fixed seed, so it never flickers.
[[nodiscard]] const QPixmap &GlassNoise() {
	static const auto result = [] {
		auto image = QImage(
			kNoiseSide,
			kNoiseSide,
			QImage::Format_ARGB32_Premultiplied);
		auto seed = uint32(2463534242U);
		for (auto y = 0; y != kNoiseSide; ++y) {
			const auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
			for (auto x = 0; x != kNoiseSide; ++x) {
				seed ^= seed << 13;
				seed ^= seed >> 17;
				seed ^= seed << 5;
				const auto alpha = int((seed >> 8) % (kNoiseMaxAlpha + 1));
				const auto value = (seed & 1) ? alpha : 0;
				line[x] = qRgba(value, value, value, alpha);
			}
		}
		return QPixmap::fromImage(std::move(image));
	}();
	return result;
}

[[nodiscard]] bool UsePatternBubble(const SimpleBubble &args) {
	return !args.selected
		&& args.outbg
		&& args.pattern
		&& !args.patternViewport.isEmpty()
		&& !args.pattern->pixmap.size().isEmpty();
}

[[nodiscard]] float64 PatternBubbleOpacity(
		const SimpleBubble &args,
		float64 wasOpacity) {
	return args.st->msgOutBg()->c.alphaF() * wasOpacity;
}

void PaintBubblePiece(
		QPainter &p,
		const SimpleBubble &args,
		QRect geometry,
		bool fromTop,
		bool tillBottom) {
	auto simple = args;
	simple.geometry = geometry;
	if (!fromTop) {
		simple.rounding.topLeft
			= simple.rounding.topRight
			= Corner::None;
	}
	if (!tillBottom) {
		simple.rounding.bottomLeft
			= simple.rounding.bottomRight
			= Corner::None;
		simple.shadowed = false;
	}
	PaintBubble(p, simple);
}

void PaintBubblePiece(
		QPainter &p,
		const SimpleBubble &args,
		QRect geometry,
		bool selected,
		bool fromTop,
		bool tillBottom) {
	auto simple = args;
	simple.selected = selected;
	PaintBubblePiece(p, simple, geometry, fromTop, tillBottom);
}

template <
	typename FillBg, // fillBg(QRect rect)
	typename FillSh, // fillSh(QRect rect)
	typename FillCorner> // fillCorner(int x, int y, int index, Corner size)
void PaintBubbleGeneric(
		const SimpleBubble &args,
		FillBg &&fillBg,
		FillSh &&fillSh,
		FillCorner &&fillCorner) {
	using namespace Images;
	const auto topLeft = args.rounding.topLeft;
	const auto topRight = args.rounding.topRight;
	const auto bottomWithTailLeft = args.rounding.bottomLeft;
	const auto bottomWithTailRight = args.rounding.bottomRight;
	const auto bottomLeft = (bottomWithTailLeft == Corner::Large)
		? Corner::Large
		: bottomWithTailLeft;
	const auto bottomRight = (bottomWithTailRight == Corner::Large)
		? Corner::Large
		: bottomWithTailRight;
	const auto rect = args.geometry;
	const auto small = BubbleRadiusSmall();
	const auto large = BubbleRadiusLarge();
	const auto cornerSize = [&](Corner corner) {
		return (corner == Corner::Large)
			? large
			: (corner == Corner::None)
			? small
			: 0;
	};
	const auto verticalSkip = [&](Corner left, Corner right) {
		return std::max(cornerSize(left), cornerSize(right));
	};
	const auto top = verticalSkip(topLeft, topRight);
	const auto bottom = verticalSkip(bottomLeft, bottomRight);
	if (top) {
		const auto left = cornerSize(topLeft);
		const auto right = cornerSize(topRight);
		if (left) {
			fillCorner(rect.left(), rect.top(), kTopLeft, topLeft);
			if (const auto add = top - left) {
				fillBg({ rect.left(), rect.top() + left, left, add });
			}
		}
		if (const auto fill = rect.width() - left - right; fill > 0) {
			fillBg({ rect.left() + left, rect.top(), fill, top });
		}
		if (right) {
			fillCorner(
				rect.left() + rect.width() - right,
				rect.top(),
				kTopRight,
				topRight);
			if (const auto add = top - right) {
				fillBg({
					rect.left() + rect.width() - right,
					rect.top() + right,
					right,
					add,
				});
			}
		}
	}
	if (const auto fill = rect.height() - top - bottom; fill > 0) {
		fillBg({ rect.left(), rect.top() + top, rect.width(), fill });
	}
	if (bottom) {
		const auto left = cornerSize(bottomLeft);
		const auto right = cornerSize(bottomRight);
		if (left) {
			fillCorner(
				rect.left(),
				rect.top() + rect.height() - left,
				kBottomLeft,
				bottomLeft);
			if (const auto add = bottom - left) {
				fillBg({
					rect.left(),
					rect.top() + rect.height() - bottom,
					left,
					add,
				});
			}
		}
		if (const auto fill = rect.width() - left - right; fill > 0) {
			fillBg({
				rect.left() + left,
				rect.top() + rect.height() - bottom,
				fill,
				bottom,
			});
		}
		if (right) {
			fillCorner(
				rect.left() + rect.width() - right,
				rect.top() + rect.height() - right,
				kBottomRight,
				bottomRight);
			if (const auto add = bottom - right) {
				fillBg({
					rect.left() + rect.width() - right,
					rect.top() + rect.height() - bottom,
					right,
					add,
				});
			}
		}
	}
	if (!args.shadowed) {
		return;
	}
	const auto shLeft = rect.x() + cornerSize(bottomLeft);
	const auto shWidth = rect.x()
		+ rect.width()
		- cornerSize(bottomRight)
		- shLeft;
	if (shWidth > 0) {
		fillSh({ shLeft, rect.y() + rect.height(), shWidth, st::msgShadow });
	}
}

void PaintPatternBubble(QPainter &p, const SimpleBubble &args) {
	const auto wasOpacity = p.opacity();
	const auto opacity = PatternBubbleOpacity(args, wasOpacity);
	const auto shadowOpacity = opacity * args.st->msgOutShadow()->c.alphaF();
	const auto pattern = args.pattern;
	const auto fillBg = [&](const QRect &rect) {
		const auto fill = rect.intersected(args.patternViewport);
		if (!fill.isEmpty()) {
			PaintPatternBubblePart(
				p,
				args.patternViewport,
				pattern->pixmap,
				fill);
		}
	};
	const auto fillSh = [&](const QRect &rect) {
		p.setOpacity(shadowOpacity);
		fillBg(rect);
		p.setOpacity(opacity);
	};
	const auto fillPattern = [&](
			int x,
			int y,
			const QImage &mask,
			QImage &cache) {
		PaintPatternBubblePart(
			p,
			args.patternViewport,
			pattern->pixmap,
			QRect(QPoint(x, y), mask.size() / int(mask.devicePixelRatio())),
			mask,
			cache);
	};
	const auto fillCorner = [&](int x, int y, int index, Corner size) {
		auto &corner = (size == Corner::Large)
			? pattern->cornersLarge[index]
			: pattern->cornersSmall[index];
		auto &cache = (size == Corner::Large)
			? (index < 2
				? pattern->cornerTopLargeCache
				: pattern->cornerBottomLargeCache)
			: (index < 2
				? pattern->cornerTopSmallCache
				: pattern->cornerBottomSmallCache);
		fillPattern(x, y, corner, cache);
	};

	p.setOpacity(opacity);
	PaintBubbleGeneric(args, fillBg, fillSh, fillCorner);
	p.setOpacity(wasOpacity);
}

void PaintSolidBubble(QPainter &p, const SimpleBubble &args) {
	const auto &st = args.st->messageStyle(args.outbg, args.selected);
	const auto &bg = st.msgBg;
	const auto sh = (args.rounding.bottomRight == Corner::None)
		? nullptr
		: &st.msgShadow;

	PaintBubbleGeneric(args, [&](const QRect &rect) {
		p.fillRect(rect, bg);
	}, [&](const QRect &rect) {
		p.fillRect(rect, *sh);
	}, [&](int x, int y, int index, Corner size) {
		auto &corners = (size == Corner::Large)
			? st.msgBgCornersLarge
			: st.msgBgCornersSmall;
		p.drawPixmap(x, y, corners.p[index]);
	});
}

[[nodiscard]] QPainterPath BubblePath(
		const QRectF &rect,
		BubbleRounding rounding) {
	const auto size = [](Corner corner) {
		return 2. * ((corner == Corner::Large)
			? BubbleRadiusLarge()
			: (corner == Corner::None)
			? BubbleRadiusSmall()
			: 0);
	};
	const auto tl = size(rounding.topLeft);
	const auto tr = size(rounding.topRight);
	const auto bl = size(rounding.bottomLeft);
	const auto br = size(rounding.bottomRight);
	auto path = QPainterPath();
	path.moveTo(rect.left() + tl / 2., rect.top());
	path.lineTo(rect.right() - tr / 2., rect.top());
	path.arcTo(rect.right() - tr, rect.top(), tr, tr, 90., -90.);
	path.lineTo(rect.right(), rect.bottom() - br / 2.);
	path.arcTo(rect.right() - br, rect.bottom() - br, br, br, 0., -90.);
	path.lineTo(rect.left() + bl / 2., rect.bottom());
	path.arcTo(rect.left(), rect.bottom() - bl, bl, bl, 270., -90.);
	path.lineTo(rect.left(), rect.top() + tl / 2.);
	path.arcTo(rect.left(), rect.top(), tl, tl, 180., -90.);
	path.closeSubpath();
	return path;
}

[[nodiscard]] QColor GlassTint(const SimpleBubble &args, bool selected) {
	auto result = args.st->messageStyle(args.outbg, selected).msgBg->c;
	result.setAlphaF(result.alphaF() * GlassAlpha());
	return result;
}

void PaintGlassBubble(QPainter &p, const SimpleBubble &args) {
	const auto path = BubblePath(args.geometry, args.rounding);
	const auto &viewport = args.patternViewport;

	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.setPen(Qt::NoPen);

	auto brush = QBrush(*args.glass);
	auto transform = QTransform::fromTranslate(viewport.x(), viewport.y());
	transform.scale(
		viewport.width() / double(args.glass->width()),
		viewport.height() / double(args.glass->height()));
	brush.setTransform(transform);
	p.setBrush(brush);
	p.drawPath(path);

	if (UsePatternBubble(args)) {
		auto simple = args;
		simple.shadowed = false;
		const auto saved = p.opacity();
		p.setOpacity(saved * GlassAlpha());
		PaintPatternBubble(p, simple);
		p.setOpacity(saved);
	} else {
		p.setBrush(GlassTint(args, args.selected));
		p.drawPath(path);
	}
	{
		const auto saved = p.opacity();
		p.setOpacity(saved * GlassNoiseOpacity());
		p.setBrush(QBrush(GlassNoise()));
		p.drawPath(path);
		p.setOpacity(saved);
	}

	const auto line = double(st::lineWidth);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(
		GlassOutline(args.st->messageStyle(false, false).msgBg->c),
		line));
	p.drawPath(BubblePath(
		QRectF(args.geometry).adjusted(
			line / 2.,
			line / 2.,
			-line / 2.,
			-line / 2.),
		args.rounding));
	p.restore();
}

} // namespace

void PaintGlass(
		QPainter &p,
		const QPixmap *glass,
		const QRect &viewport,
		const QRect &rect,
		QColor tint) {
	if (!glass || viewport.isEmpty()) {
		p.fillRect(rect, tint);
		return;
	}
	const auto sx = glass->width() / double(viewport.width());
	const auto sy = glass->height() / double(viewport.height());
	const auto smooth = p.testRenderHint(QPainter::SmoothPixmapTransform);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.drawPixmap(QRectF(rect), *glass, QRectF(
		(rect.x() - viewport.x()) * sx,
		(rect.y() - viewport.y()) * sy,
		rect.width() * sx,
		rect.height() * sy));
	p.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
	tint.setAlphaF(tint.alphaF() * GlassAlpha());
	p.fillRect(rect, tint);
	{
		const auto saved = p.opacity();
		p.setOpacity(saved * GlassNoiseOpacity());
		p.fillRect(rect, QBrush(GlassNoise()));
		p.setOpacity(saved);
	}
}

QColor GlassOutline(const QColor &background) {
	const auto value = GlassValue(GlassSetting::Outline);
	return (background.lightness() < 128)
		? QColor(255, 255, 255, value * 255 / 100)
		: QColor(0, 0, 0, value * 122 / 80);
}

std::unique_ptr<BubblePattern> PrepareBubblePattern(
		not_null<const style::palette*> st) {
	auto result = std::make_unique<Ui::BubblePattern>();
	result->cornersSmall = Images::CornersMask(BubbleRadiusSmall());
	result->cornersLarge = Images::CornersMask(BubbleRadiusLarge());
	const auto addShadow = [&](QImage &bottomCorner) {
		auto result = QImage(
			bottomCorner.width(),
			(bottomCorner.height()
				+ st::msgShadow * int(bottomCorner.devicePixelRatio())),
			QImage::Format_ARGB32_Premultiplied);
		result.fill(Qt::transparent);
		result.setDevicePixelRatio(bottomCorner.devicePixelRatio());
		auto p = QPainter(&result);
		p.setOpacity(st->msgInShadow()->c.alphaF());
		p.drawImage(0, st::msgShadow, bottomCorner);
		p.setOpacity(1.);
		p.drawImage(0, 0, bottomCorner);
		p.end();

		bottomCorner = std::move(result);
	};
	addShadow(result->cornersSmall[2]);
	addShadow(result->cornersSmall[3]);
	result->cornerTopSmallCache = QImage(
		result->cornersSmall[0].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerTopLargeCache = QImage(
		result->cornersLarge[0].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerBottomSmallCache = QImage(
		result->cornersSmall[2].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerBottomLargeCache = QImage(
		result->cornersLarge[2].size(),
		QImage::Format_ARGB32_Premultiplied);
	return result;
}

void FinishBubblePatternOnMain(not_null<BubblePattern*> pattern) {
	pattern->tailCache = QImage(
		pattern->tailLeft.size(),
		QImage::Format_ARGB32_Premultiplied);
}

void PaintBubble(QPainter &p, const SimpleBubble &args) {
	if (args.glass && !args.patternViewport.isEmpty()) {
		PaintGlassBubble(p, args);
	} else if (UsePatternBubble(args)) {
		PaintPatternBubble(p, args);
	} else {
		PaintSolidBubble(p, args);
	}
}

void PaintBubble(QPainter &p, const ComplexBubble &args) {
	if (args.selection.empty()) {
		PaintBubble(p, args.simple);
		return;
	}
	const auto rect = args.simple.geometry;
	const auto left = rect.x();
	const auto width = rect.width();
	const auto top = rect.y();
	const auto bottom = top + rect.height();
	if (args.simple.glass && !args.simple.patternViewport.isEmpty()) {
		PaintBubble(p, args.simple);
		const auto path = BubblePath(rect, args.simple.rounding);
		const auto tint = GlassTint(args.simple, true);
		for (const auto &selected : args.selection) {
			p.save();
			p.setRenderHint(QPainter::Antialiasing);
			p.setClipRect(
				QRect(left, selected.top, width, selected.height),
				Qt::IntersectClip);
			p.fillPath(path, tint);
			p.restore();
		}
		return;
	}
	auto from = top;
	for (const auto &selected : args.selection) {
		if (selected.top > from) {
			PaintBubblePiece(
				p,
				args.simple,
				QRect(left, from, width, selected.top - from),
				false,
				(from <= top),
				false);
		}
		PaintBubblePiece(
			p,
			args.simple,
			QRect(left, selected.top, width, selected.height),
			true,
			(selected.top <= top),
			(selected.top + selected.height >= bottom));
		from = selected.top + selected.height;
	}
	if (from < bottom) {
		PaintBubblePiece(
			p,
			args.simple,
			QRect(left, from, width, bottom - from),
			false,
			false,
			true);
	}
}

void PaintBubble(QPainter &p, const BubbleWithGaps &with) {
	if (with.gaps.empty()) {
		PaintBubble(p, with.simple);
		return;
	}
	// Torn bubbles stay opaque, their edges are painted from solid masks.
	auto plain = with.simple;
	plain.glass = nullptr;
	const auto args = BubbleWithGaps{
		.simple = plain,
		.gaps = with.gaps,
		.torn = with.torn,
	};
	const auto rect = args.simple.geometry;
	const auto left = rect.x();
	const auto width = rect.width();
	const auto top = rect.y();
	const auto bottom = top + rect.height();
	const auto pattern = UsePatternBubble(args.simple);
	const auto paintStrip = [&](
			const QImage &mask,
			QImage &patternCache,
			QImage &solidCache,
			QColor &solidColor,
			int y) {
		const auto target = QRect(
			left,
			y,
			width,
			mask.height() / int(mask.devicePixelRatio()));
		if (pattern) {
			const auto wasOpacity = p.opacity();
			p.setOpacity(PatternBubbleOpacity(args.simple, wasOpacity));
			PaintPatternBubblePart(
				p,
				args.simple.patternViewport,
				args.simple.pattern->pixmap,
				target,
				mask,
				patternCache);
			p.setOpacity(wasOpacity);
		} else {
			const auto &st = args.simple.st->messageStyle(
				args.simple.outbg,
				args.simple.selected);
			const auto color = st.msgBg->c;
			if (solidCache.size() != mask.size() || solidColor != color) {
				if (solidCache.size() != mask.size()) {
					solidCache = QImage(
						mask.size(),
						QImage::Format_ARGB32_Premultiplied);
					solidCache.setDevicePixelRatio(mask.devicePixelRatio());
				}
				style::colorizeImage(mask, color, &solidCache);
				solidColor = color;
			}
			p.drawImage(target, solidCache);
		}
	};
	const auto torn = args.torn;
	const auto stripHeight = torn->maskTop.height()
		/ int(torn->maskTop.devicePixelRatio());
	auto from = top;
	for (const auto &gap : args.gaps) {
		const auto gapTop = gap.top;
		const auto gapBottom = gap.top + gap.height;
		if (gapTop > from) {
			PaintBubblePiece(
				p,
				args.simple,
				QRect(left, from, width, gapTop - from),
				(from <= top),
				false);
			paintStrip(
				torn->maskBottom,
				torn->patternCacheBottom,
				torn->solidCacheBottom,
				torn->solidColorBottom,
				gapTop);
		}
		if (gapBottom < bottom) {
			paintStrip(
				torn->maskTop,
				torn->patternCacheTop,
				torn->solidCacheTop,
				torn->solidColorTop,
				gapBottom - stripHeight);
		}
		from = gapBottom;
	}
	if (from < bottom) {
		PaintBubblePiece(
			p,
			args.simple,
			QRect(left, from, width, bottom - from),
			false,
			true);
	}
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target) {
	const auto factor = pixmap.devicePixelRatio();
	if (viewport.size() * factor == pixmap.size()) {
		const auto fill = target.intersected(viewport);
		if (fill.isEmpty()) {
			return;
		}
		p.drawPixmap(fill, pixmap, QRect(
			(fill.topLeft() - viewport.topLeft()) * factor,
			fill.size() * factor));
	} else {
		const auto to = viewport;
		const auto from = QRect(QPoint(), pixmap.size());
		const auto deviceRect = QRect(
			QPoint(),
			QSize(p.device()->width(), p.device()->height()));
		const auto clip = (target != deviceRect);
		if (clip) {
			p.setClipRect(target);
		}
		p.drawPixmap(to, pixmap, from);
		if (clip) {
			p.setClipping(false);
		}
	}
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target,
		const QImage &mask,
		QImage &cache) {
	Expects(mask.bytesPerLine() == mask.width() * 4);
	Expects(mask.format() == QImage::Format_ARGB32_Premultiplied);

	if (cache.size() != mask.size()) {
		cache = QImage(
			mask.size(),
			QImage::Format_ARGB32_Premultiplied);
	}
	cache.setDevicePixelRatio(mask.devicePixelRatio());
	Assert(cache.bytesPerLine() == cache.width() * 4);
	memcpy(cache.bits(), mask.constBits(), mask.sizeInBytes());

	auto q = QPainter(&cache);
	q.setCompositionMode(QPainter::CompositionMode_SourceIn);
	PaintPatternBubblePart(
		q,
		viewport.translated(-target.topLeft()),
		pixmap,
		QRect(QPoint(), cache.size() / int(cache.devicePixelRatio())));
	q.end();

	p.drawImage(target, cache);
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target,
		Fn<void(QPainter&)> paintContent,
		QImage &cache) {
	Expects(paintContent != nullptr);

	const auto targetOrigin = target.topLeft();
	const auto targetSize = target.size();
	if (cache.size() != targetSize * style::DevicePixelRatio()) {
		cache = QImage(
			target.size() * style::DevicePixelRatio(),
			QImage::Format_ARGB32_Premultiplied);
		cache.setDevicePixelRatio(style::DevicePixelRatio());
	}
	cache.fill(Qt::transparent);
	auto q = QPainter(&cache);
	q.translate(-targetOrigin);
	paintContent(q);
	q.translate(targetOrigin);
	q.setCompositionMode(QPainter::CompositionMode_SourceIn);
	PaintPatternBubblePart(
		q,
		viewport.translated(-targetOrigin),
		pixmap,
		QRect(QPoint(), targetSize));
	q.end();

	p.drawImage(target, cache);
}

} // namespace Ui
