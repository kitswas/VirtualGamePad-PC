#include "gamepaddiagram.hpp"

#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QRectF>
#include <QSizePolicy>
#include <QStringView>
#include <QToolTip>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace
{
constexpr double kPaddingPx = 8.0;
constexpr double kPreferredScalePx = 24.0;
constexpr double kCanvasWidthU = 24.0;
constexpr double kCanvasHeightU = 8.6;
constexpr int kMinLegendFontPx = 7;
constexpr int kMaxLegendFontPx = 9;
constexpr int kMinLabelFontPx = 7;
constexpr int kMaxLabelFontPx = 12;

enum class CellShape
{
	RoundedRect,
	Ellipse
};

struct CellGeometry
{
	KeymapTarget target;
	QStringView legend;
	QStringView accessibleName;
	QRectF rect;
	CellShape shape = CellShape::RoundedRect;
};

// All positions are in gamepad units on a fixed 24.0u x 8.6u canvas.
// clang-format off
const std::array<CellGeometry, 24> kCells = {{
	{KeymapTarget::forTrigger(Trigger::Left), QStringView(u"LT"), QStringView(u"Left Trigger"), QRectF(1.20, 0.10, 2.60, 1.00), CellShape::RoundedRect},
	{KeymapTarget::forTrigger(Trigger::Right), QStringView(u"RT"), QStringView(u"Right Trigger"), QRectF(20.20, 0.10, 2.60, 1.00), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_LeftShoulder), QStringView(u"LB"), QStringView(u"Left Shoulder"), QRectF(1.20, 1.20, 2.60, 1.00), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_RightShoulder), QStringView(u"RB"), QStringView(u"Right Shoulder"), QRectF(20.20, 1.20, 2.60, 1.00), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_View), QStringView(u"View"), QStringView(u"View"), QRectF(9.00, 1.20, 2.60, 1.00), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_Menu), QStringView(u"Menu"), QStringView(u"Menu"), QRectF(12.40, 1.20, 2.60, 1.00), CellShape::RoundedRect},

	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Up), QStringView(u"L\u2191"), QStringView(u"Left Stick Up"), QRectF(2.655, 2.60, 1.65, 1.02), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Down), QStringView(u"L\u2193"), QStringView(u"Left Stick Down"), QRectF(2.655, 5.48, 1.65, 1.02), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Left), QStringView(u"L\u2190"), QStringView(u"Left Stick Left"), QRectF(0.97, 3.99, 1.58, 1.12), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Right), QStringView(u"L\u2192"), QStringView(u"Left Stick Right"), QRectF(4.41, 3.99, 1.58, 1.12), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_LeftThumbstick), QStringView(u"L3"), QStringView(u"Left Stick Click"), QRectF(2.63, 3.70, 1.70, 1.70), CellShape::Ellipse},

	{KeymapTarget::forButton(GamepadButtons_DPadUp), QStringView(u"D\u2191"), QStringView(u"D-Pad Up"), QRectF(8.02, 4.595, 1.80, 1.10), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_DPadDown), QStringView(u"D\u2193"), QStringView(u"D-Pad Down"), QRectF(8.02, 7.005, 1.80, 1.10), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_DPadLeft), QStringView(u"D\u2190"), QStringView(u"D-Pad Left"), QRectF(6.19, 5.775, 1.75, 1.15), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_DPadRight), QStringView(u"D\u2192"), QStringView(u"D-Pad Right"), QRectF(9.90, 5.775, 1.75, 1.15), CellShape::RoundedRect},

	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Up), QStringView(u"R\u2191"), QStringView(u"Right Stick Up"), QRectF(13.485, 4.30, 1.65, 1.02), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Down), QStringView(u"R\u2193"), QStringView(u"Right Stick Down"), QRectF(13.485, 7.18, 1.65, 1.02), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Left), QStringView(u"R\u2190"), QStringView(u"Right Stick Left"), QRectF(11.80, 5.69, 1.58, 1.12), CellShape::RoundedRect},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Right), QStringView(u"R\u2192"), QStringView(u"Right Stick Right"), QRectF(15.24, 5.69, 1.58, 1.12), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_RightThumbstick), QStringView(u"R3"), QStringView(u"Right Stick Click"), QRectF(13.46, 5.40, 1.70, 1.70), CellShape::Ellipse},

	{KeymapTarget::forButton(GamepadButtons_Y), QStringView(u"Y"), QStringView(u"Y Button"), QRectF(19.20, 2.915, 2.15, 1.15), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_X), QStringView(u"X"), QStringView(u"X Button"), QRectF(16.97, 4.145, 2.15, 1.15), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_B), QStringView(u"B"), QStringView(u"B Button"), QRectF(21.43, 4.145, 2.15, 1.15), CellShape::RoundedRect},
	{KeymapTarget::forButton(GamepadButtons_A), QStringView(u"A"), QStringView(u"A Button"), QRectF(19.20, 5.375, 2.15, 1.15), CellShape::RoundedRect},
}};
// clang-format on

struct CanvasTransform
{
	double scale = 1.0;
	double originX = 0.0;
	double originY = 0.0;
};

CanvasTransform canvasTransform(const QSize &size)
{
	const double usableWidth = std::max(1.0, static_cast<double>(size.width()) - 2.0 * kPaddingPx);
	const double usableHeight = std::max(1.0, static_cast<double>(size.height()) - 2.0 * kPaddingPx);
	const double scale = std::min(usableWidth / kCanvasWidthU, usableHeight / kCanvasHeightU);
	CanvasTransform transform;
	transform.scale = scale;
	transform.originX = (static_cast<double>(size.width()) - kCanvasWidthU * scale) / 2.0;
	transform.originY = (static_cast<double>(size.height()) - kCanvasHeightU * scale) / 2.0;
	return transform;
}

QColor mixColor(const QColor &from, const QColor &to, qreal amount)
{
	const float t = static_cast<float>(std::clamp(amount, 0.0, 1.0));
	return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * t,
							from.greenF() + (to.greenF() - from.greenF()) * t,
							from.blueF() + (to.blueF() - from.blueF()) * t,
							from.alphaF() + (to.alphaF() - from.alphaF()) * t);
}

struct FittedLabel
{
	QFont font;
	QString text;
};

FittedLabel fitCellLabel(const QString &label, const QRectF &area, const QFont &baseFont)
{
	FittedLabel result;
	QFont fallbackFont = baseFont;
	fallbackFont.setPixelSize(kMinLabelFontPx);
	result.font = fallbackFont;
	if (label.isEmpty() || area.width() <= 0.0 || area.height() <= 0.0)
		return result;

	for (int px = kMaxLabelFontPx; px >= kMinLabelFontPx; --px)
	{
		QFont font = baseFont;
		font.setPixelSize(px);
		const QFontMetricsF metrics(font);
		if (metrics.height() > area.height())
			continue;
		if (metrics.horizontalAdvance(label) <= area.width())
		{
			result.font = font;
			result.text = label;
			return result;
		}
		if (px == kMinLabelFontPx)
		{
			result.font = font;
			result.text = metrics.elidedText(label, Qt::ElideRight, area.width());
			return result;
		}
	}

	const QFontMetricsF fallbackMetrics(fallbackFont);
	result.text = fallbackMetrics.elidedText(label, Qt::ElideRight, area.width());
	return result;
}
} // namespace

GamepadDiagram::GamepadDiagram(QWidget *parent) : QWidget(parent)
{
	QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);

	m_labels.resize(kCells.size());
}

void GamepadDiagram::setSnapshot(GamepadDiagramSnapshot snapshot)
{
	m_selected = snapshot.selected;
	m_labels.assign(kCells.size(), {});

	for (const GamepadDiagramItem &item : snapshot.items)
	{
		for (std::size_t i = 0; i < kCells.size(); ++i)
		{
			if (kCells[i].target == item.target)
			{
				m_labels[i] = item.label.trimmed();
				break;
			}
		}
	}

	update();
}

QSize GamepadDiagram::sizeHint() const
{
	const int hintWidth =
		static_cast<int>(std::lround(kCanvasWidthU * kPreferredScalePx + 2.0 * kPaddingPx));
	return QSize(hintWidth, heightForWidth(hintWidth));
}

bool GamepadDiagram::hasHeightForWidth() const
{
	return true;
}

int GamepadDiagram::heightForWidth(int width) const
{
	const double usableWidth = std::max(0.0, static_cast<double>(width) - 2.0 * kPaddingPx);
	const double scale = usableWidth / kCanvasWidthU;
	return static_cast<int>(std::ceil(kCanvasHeightU * scale + 2.0 * kPaddingPx));
}

int GamepadDiagram::cellIndexAt(const QPointF &position) const
{
	const CanvasTransform transform = canvasTransform(size());
	if (transform.scale <= 0.0)
		return -1;

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		const CellGeometry &cell = kCells[i];
		const QRectF rect(transform.originX + cell.rect.x() * transform.scale,
						  transform.originY + cell.rect.y() * transform.scale,
						  cell.rect.width() * transform.scale,
						  cell.rect.height() * transform.scale);
		if (cell.shape == CellShape::Ellipse)
		{
			if (rect.width() <= 0.0 || rect.height() <= 0.0)
				continue;
			const double dx = (position.x() - rect.center().x()) / (rect.width() / 2.0);
			const double dy = (position.y() - rect.center().y()) / (rect.height() / 2.0);
			if (dx * dx + dy * dy <= 1.0)
				return static_cast<int>(i);
		}
		else if (rect.contains(position))
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

void GamepadDiagram::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton)
	{
		const int index = cellIndexAt(event->position());
		if (index >= 0 && static_cast<std::size_t>(index) < kCells.size())
		{
			emit targetActivated(kCells[static_cast<std::size_t>(index)].target);
			event->accept();
			return;
		}
	}
	QWidget::mousePressEvent(event);
}

bool GamepadDiagram::event(QEvent *event)
{
	if (event->type() == QEvent::ToolTip)
	{
		const QHelpEvent *helpEvent = static_cast<QHelpEvent *>(event);
		const int index = cellIndexAt(helpEvent->pos());
		if (index >= 0 && static_cast<std::size_t>(index) < kCells.size())
		{
			const std::size_t cellIndex = static_cast<std::size_t>(index);
			const QString label = cellIndex < m_labels.size() ? m_labels[cellIndex] : QString();
			const QString value = label.isEmpty() ? QStringLiteral("Not bound") : label;
			const QString text = kCells[cellIndex].accessibleName.toString() + QStringLiteral(": ") + value;
			QToolTip::showText(helpEvent->globalPos(), text, this);
			return true;
		}
		QToolTip::hideText();
		return true;
	}
	return QWidget::event(event);
}

void GamepadDiagram::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	if (width() <= 0 || height() <= 0)
		return;

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.setRenderHint(QPainter::TextAntialiasing, true);

	const CanvasTransform transform = canvasTransform(size());
	const double scale = transform.scale;
	if (scale <= 0.0)
		return;

	auto mapRect = [&](double x, double y, double w, double h)
	{
		return QRectF(transform.originX + x * scale, transform.originY + y * scale, w * scale, h * scale);
	};
	auto mapPoint = [&](double x, double y)
	{
		return QPointF(transform.originX + x * scale, transform.originY + y * scale);
	};

	const QPalette pal = palette();
	const QColor windowColor = pal.color(QPalette::Window);
	const QColor baseColor = pal.color(QPalette::Base);
	const QColor textColor = pal.color(QPalette::Text);
	const QColor midColor = pal.color(QPalette::Mid);
	const QColor highlightColor = pal.color(QPalette::Highlight);
	const QColor highlightedTextColor = pal.color(QPalette::HighlightedText);

	const QColor bodyFill = mixColor(windowColor, midColor, 0.28);
	const QColor bodyBorder = mixColor(windowColor, textColor, 0.32);
	const QColor faceBorderBase = mixColor(baseColor, textColor, 0.26);
	const double bodyPenWidth = std::max(1.0, 0.055 * scale);

	QPainterPath bodyPath;
	bodyPath.moveTo(mapPoint(12.0, 0.68));
	bodyPath.cubicTo(mapPoint(15.6, 0.68), mapPoint(19.1, 0.76), mapPoint(21.10, 0.90));
	bodyPath.cubicTo(mapPoint(22.65, 1.03), mapPoint(23.60, 1.76), mapPoint(23.85, 2.60));
	bodyPath.cubicTo(mapPoint(24.08, 3.50), mapPoint(23.85, 5.00), mapPoint(23.55, 6.10));
	bodyPath.cubicTo(mapPoint(23.30, 7.10), mapPoint(23.25, 8.10), mapPoint(21.95, 8.55));
	bodyPath.cubicTo(mapPoint(21.50, 8.74), mapPoint(20.85, 8.58), mapPoint(20.20, 8.40));
	bodyPath.cubicTo(mapPoint(17.55, 8.28), mapPoint(14.80, 8.42), mapPoint(12.0, 8.45));
	bodyPath.cubicTo(mapPoint(9.20, 8.42), mapPoint(6.45, 8.28), mapPoint(3.80, 8.40));
	bodyPath.cubicTo(mapPoint(3.15, 8.58), mapPoint(2.50, 8.74), mapPoint(2.05, 8.55));
	bodyPath.cubicTo(mapPoint(0.75, 8.10), mapPoint(0.70, 7.10), mapPoint(0.45, 6.10));
	bodyPath.cubicTo(mapPoint(0.15, 5.00), mapPoint(-0.08, 3.50), mapPoint(0.15, 2.60));
	bodyPath.cubicTo(mapPoint(0.40, 1.76), mapPoint(1.35, 1.03), mapPoint(2.90, 0.90));
	bodyPath.cubicTo(mapPoint(4.90, 0.76), mapPoint(8.40, 0.68), mapPoint(12.0, 0.68));
	bodyPath.closeSubpath();

	painter.setPen(QPen(bodyBorder, bodyPenWidth));
	painter.setBrush(bodyFill);
	painter.drawPath(bodyPath);

	const QColor ringColor = mixColor(bodyFill, textColor, 0.18);
	const double ringPenWidth = std::max(1.0, 0.035 * scale);
	painter.setPen(QPen(ringColor, ringPenWidth));
	painter.setBrush(Qt::NoBrush);
	painter.drawEllipse(mapRect(3.48 - 1.42, 4.55 - 1.42, 2.84, 2.84));
	painter.drawEllipse(mapRect(14.31 - 1.42, 6.25 - 1.42, 2.84, 2.84));

	const QColor hubFill = mixColor(bodyFill, midColor, 0.22);
	const QColor hubBorder = mixColor(bodyFill, textColor, 0.24);
	painter.setPen(QPen(hubBorder, std::max(1.0, 0.03 * scale)));
	painter.setBrush(hubFill);
	painter.drawEllipse(mapRect(8.92 - 0.62, 6.35 - 0.62, 1.24, 1.24));

	const QFont baseFont = font();

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		const CellGeometry &cell = kCells[i];
		const QRectF cellRect =
			mapRect(cell.rect.x(), cell.rect.y(), cell.rect.width(), cell.rect.height());
		if (cellRect.width() <= 0.0 || cellRect.height() <= 0.0)
			continue;

		const QString label = i < m_labels.size() ? m_labels[i] : QString();
		const bool bound = !label.isEmpty();
		const bool selected = m_selected && *m_selected == cell.target;

		QColor faceFill = baseColor;
		QColor faceBorder = faceBorderBase;
		if (selected)
		{
			faceFill = highlightColor;
			faceBorder = mixColor(highlightColor, textColor, 0.18);
		}
		else if (bound)
		{
			faceFill = mixColor(baseColor, highlightColor, 0.16);
			faceBorder = mixColor(faceBorderBase, highlightColor, 0.35);
		}

		const double borderWidth = selected ? std::max(1.6, 0.075 * scale) : std::max(1.0, 0.045 * scale);
		QPainterPath shapePath;
		if (cell.shape == CellShape::Ellipse)
		{
			shapePath.addEllipse(cellRect);
		}
		else
		{
			const double radius =
				std::min(0.16 * scale, 0.30 * std::min(cellRect.width(), cellRect.height()));
			shapePath.addRoundedRect(cellRect, radius, radius);
		}

		painter.setPen(QPen(faceBorder, borderWidth));
		painter.setBrush(faceFill);
		painter.drawPath(shapePath);

		QRectF inner;
		if (cell.shape == CellShape::Ellipse)
		{
			const double insetX = cellRect.width() * 0.15;
			const double insetY = cellRect.height() * 0.16;
			inner = cellRect.adjusted(insetX, insetY, -insetX, -insetY);
		}
		else
		{
			const double innerPad = std::max(1.0, 0.06 * scale);
			inner = cellRect.adjusted(innerPad, innerPad, -innerPad, -innerPad);
		}
		if (inner.width() <= 0.0 || inner.height() <= 0.0)
			continue;

		painter.save();
		painter.setClipPath(shapePath);

		QFont legendFont = baseFont;
		const int legendPx =
			std::clamp(static_cast<int>(std::lround(0.32 * scale)), kMinLegendFontPx, kMaxLegendFontPx);
		legendFont.setPixelSize(legendPx);
		const QFontMetricsF legendMetrics(legendFont);
		const double legendHeight = legendMetrics.height();
		const QRectF legendArea(inner.left(), inner.top(), inner.width(), legendHeight);
		QColor legendColor = selected ? highlightedTextColor : mixColor(faceFill, textColor, 0.50);
		if (selected)
			legendColor.setAlphaF(0.8f);
		painter.setFont(legendFont);
		painter.setPen(legendColor);
		painter.drawText(legendArea, Qt::AlignCenter, cell.legend.toString());

		const double gap = std::max(0.5, 0.02 * scale);
		const double labelTop = legendArea.bottom() + gap;
		const QRectF labelArea(inner.left(),
							   labelTop,
							   inner.width(),
							   std::max(0.0, inner.bottom() - labelTop));
		if (labelArea.height() > 0.0)
		{
			const QString shownLabel = bound ? label : QStringLiteral("\u2013");
			const FittedLabel fitted = fitCellLabel(shownLabel, labelArea, baseFont);
			if (!fitted.text.isEmpty())
			{
				QColor labelColor = selected ? highlightedTextColor : textColor;
				if (!bound)
				{
					labelColor = selected ? mixColor(faceFill, highlightedTextColor, 0.55)
										  : mixColor(faceFill, textColor, 0.40);
				}
				painter.setFont(fitted.font);
				painter.setPen(labelColor);
				painter.drawText(labelArea, Qt::AlignCenter, fitted.text);
			}
		}

		painter.restore();
	}
}
