#include "gamepaddiagram.hpp"

#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QSizeF>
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
constexpr double kPreferredWidthPx = 640.0;
constexpr double kReferenceScale = 0.32;
constexpr double kPillHeightU = 68.0;
constexpr double kStickOuterRadiusU = 200.0;
constexpr double kStickKnobRadiusU = 84.0;
const QRectF kCanvas(-40.0, -20.0, 2160.0, 900.0);

enum class ControlShape
{
	Pill,
	Circle,
	Stick
};

struct CellGeometry
{
	KeymapTarget target;
	QStringView legend;
	QStringView accessibleName;
	QPointF chipAnchor;
	double maxChipWidthU = 0.0;
	bool fixedPill = false;
	ControlShape controlShape = ControlShape::Circle;
	QPointF controlCenter;
	double controlRadius = 0.0;
};

// Positions are in the SVG canvas coordinates (matching the viewBox of
// res/diagrams/gamepad_{light,night}.svg). Triggers and shoulders are pills;
// every other target has a label chip anchored next to its artwork.
// clang-format off
const std::array<CellGeometry, 24> kCells = {{
	{KeymapTarget::forTrigger(Trigger::Left), QStringView(u"LT"), QStringView(u"Left Trigger"), QPointF(752.0, 46.0), 300.0, true, ControlShape::Pill, QPointF(), 0.0},
	{KeymapTarget::forTrigger(Trigger::Right), QStringView(u"RT"), QStringView(u"Right Trigger"), QPointF(1181.0, 46.0), 300.0, true, ControlShape::Pill, QPointF(), 0.0},
	{KeymapTarget::forButton(GamepadButtons_LeftShoulder), QStringView(u"LB"), QStringView(u"Left Shoulder"), QPointF(752.0, 126.0), 300.0, true, ControlShape::Pill, QPointF(), 0.0},
	{KeymapTarget::forButton(GamepadButtons_RightShoulder), QStringView(u"RB"), QStringView(u"Right Shoulder"), QPointF(1181.0, 126.0), 300.0, true, ControlShape::Pill, QPointF(), 0.0},

	{KeymapTarget::forButton(GamepadButtons_View), QStringView(), QStringView(u"View"), QPointF(752.0, 415.0), 210.0, false, ControlShape::Circle, QPointF(751.0, 315.0), 61.0},
	{KeymapTarget::forButton(GamepadButtons_Menu), QStringView(), QStringView(u"Menu"), QPointF(1181.0, 415.0), 210.0, false, ControlShape::Circle, QPointF(1181.0, 316.0), 61.0},

	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Up), QStringView(u"\u2191"), QStringView(u"Left Stick Up"), QPointF(235.0, 105.0), 180.0, false, ControlShape::Stick, QPointF(235.0, 232.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Down), QStringView(u"\u2193"), QStringView(u"Left Stick Down"), QPointF(235.0, 364.0), 180.0, false, ControlShape::Stick, QPointF(235.0, 232.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Left), QStringView(u"\u2190"), QStringView(u"Left Stick Left"), QPointF(105.0, 234.0), 160.0, false, ControlShape::Stick, QPointF(235.0, 232.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Right), QStringView(u"\u2192"), QStringView(u"Left Stick Right"), QPointF(366.0, 234.0), 160.0, false, ControlShape::Stick, QPointF(235.0, 232.0), kStickOuterRadiusU},
	{KeymapTarget::forButton(GamepadButtons_LeftThumbstick), QStringView(u"L3"), QStringView(u"Left Stick Click"), QPointF(235.0, 492.0), 220.0, false, ControlShape::Circle, QPointF(235.0, 232.0), kStickKnobRadiusU},

	{KeymapTarget::forButton(GamepadButtons_DPadUp), QStringView(), QStringView(u"D-Pad Up"), QPointF(655.0, 505.0), 210.0, false, ControlShape::Circle, QPointF(506.0, 537.0), 79.0},
	{KeymapTarget::forButton(GamepadButtons_DPadDown), QStringView(), QStringView(u"D-Pad Down"), QPointF(695.0, 765.0), 210.0, false, ControlShape::Circle, QPointF(503.0, 744.0), 80.0},
	{KeymapTarget::forButton(GamepadButtons_DPadLeft), QStringView(), QStringView(u"D-Pad Left"), QPointF(220.0, 645.0), 200.0, false, ControlShape::Circle, QPointF(402.0, 643.0), 80.0},
	{KeymapTarget::forButton(GamepadButtons_DPadRight), QStringView(), QStringView(u"D-Pad Right"), QPointF(800.0, 640.0), 210.0, false, ControlShape::Circle, QPointF(608.0, 640.0), 79.0},

	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Up), QStringView(u"\u2191"), QStringView(u"Right Stick Up"), QPointF(1483.0, 496.0), 180.0, false, ControlShape::Stick, QPointF(1483.0, 629.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Down), QStringView(u"\u2193"), QStringView(u"Right Stick Down"), QPointF(1483.0, 760.0), 180.0, false, ControlShape::Stick, QPointF(1483.0, 629.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Left), QStringView(u"\u2190"), QStringView(u"Right Stick Left"), QPointF(1350.0, 630.0), 160.0, false, ControlShape::Stick, QPointF(1483.0, 629.0), kStickOuterRadiusU},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Right), QStringView(u"\u2192"), QStringView(u"Right Stick Right"), QPointF(1616.0, 630.0), 160.0, false, ControlShape::Stick, QPointF(1483.0, 629.0), kStickOuterRadiusU},
	{KeymapTarget::forButton(GamepadButtons_RightThumbstick), QStringView(u"R3"), QStringView(u"Right Stick Click"), QPointF(1170.0, 630.0), 220.0, false, ControlShape::Circle, QPointF(1483.0, 629.0), kStickKnobRadiusU},

	{KeymapTarget::forButton(GamepadButtons_Y), QStringView(), QStringView(u"Y Button"), QPointF(1510.0, 112.0), 220.0, false, ControlShape::Circle, QPointF(1714.0, 120.0), 79.0},
	{KeymapTarget::forButton(GamepadButtons_X), QStringView(), QStringView(u"X Button"), QPointF(1415.0, 222.0), 220.0, false, ControlShape::Circle, QPointF(1610.0, 223.0), 79.0},
	{KeymapTarget::forButton(GamepadButtons_B), QStringView(), QStringView(u"B Button"), QPointF(2000.0, 219.0), 210.0, false, ControlShape::Circle, QPointF(1817.0, 219.0), 79.0},
	{KeymapTarget::forButton(GamepadButtons_A), QStringView(), QStringView(u"A Button"), QPointF(1760.0, 448.0), 220.0, false, ControlShape::Circle, QPointF(1712.0, 325.0), 79.0},
}};
// clang-format on

struct CanvasTransform
{
	double scale = 0.0;
	double originX = 0.0;
	double originY = 0.0;
};

CanvasTransform canvasTransform(const QSize &size)
{
	const double usableWidth = std::max(0.0, static_cast<double>(size.width()) - 2.0 * kPaddingPx);
	const double usableHeight = std::max(0.0, static_cast<double>(size.height()) - 2.0 * kPaddingPx);
	const double scale = std::min(usableWidth / kCanvas.width(), usableHeight / kCanvas.height());
	CanvasTransform transform;
	transform.scale = scale;
	transform.originX = (static_cast<double>(size.width()) - kCanvas.width() * scale) / 2.0;
	transform.originY = (static_cast<double>(size.height()) - kCanvas.height() * scale) / 2.0;
	return transform;
}

QPointF mapPoint(const CanvasTransform &transform, const QPointF &point)
{
	return QPointF(transform.originX + (point.x() - kCanvas.left()) * transform.scale,
				   transform.originY + (point.y() - kCanvas.top()) * transform.scale);
}

QRectF mapRect(const CanvasTransform &transform, const QPointF &center, double width, double height)
{
	const QPointF mapped = mapPoint(transform, center);
	const double scaledWidth = width * transform.scale;
	const double scaledHeight = height * transform.scale;
	return QRectF(mapped.x() - scaledWidth / 2.0,
				  mapped.y() - scaledHeight / 2.0,
				  scaledWidth,
				  scaledHeight);
}

QColor mixColor(const QColor &from, const QColor &to, qreal amount)
{
	const float t = static_cast<float>(std::clamp(amount, 0.0, 1.0));
	return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * t,
							from.greenF() + (to.greenF() - from.greenF()) * t,
							from.blueF() + (to.blueF() - from.blueF()) * t,
							from.alphaF() + (to.alphaF() - from.alphaF()) * t);
}

struct ChipLayout
{
	QRectF rect;
	QString legend;
	QString label;
	bool bound = false;
};

struct DiagramLayout
{
	CanvasTransform transform;
	QFont labelFont;
	QFont legendFont;
	double padX = 0.0;
	double textGap = 0.0;
	std::array<ChipLayout, kCells.size()> chips;
};

DiagramLayout computeLayout(const QWidget &widget, const std::vector<QString> &labels)
{
	DiagramLayout layout;
	layout.transform = canvasTransform(widget.size());
	const double scale = layout.transform.scale;
	if (scale <= 0.0)
		return layout;

	const double ratio = scale / kReferenceScale;
	const int labelPx = std::clamp(static_cast<int>(std::lround(11.0 * ratio)), 7, 18);
	const int legendPx = std::clamp(static_cast<int>(std::lround(9.0 * ratio)), 6, 15);
	layout.labelFont = widget.font();
	layout.labelFont.setPixelSize(labelPx);
	layout.legendFont = widget.font();
	layout.legendFont.setPixelSize(legendPx);
	layout.legendFont.setWeight(QFont::DemiBold);
	const QFontMetricsF labelMetrics(layout.labelFont);
	const QFontMetricsF legendMetrics(layout.legendFont);
	layout.padX = std::max(3.0, std::round(5.0 * ratio));
	layout.textGap = std::max(1.5, std::round(2.5 * ratio));
	const double padY = std::max(2.0, std::round(3.0 * ratio));
	const double chipHeight = std::max(labelMetrics.height(), legendMetrics.height()) + 2.0 * padY;

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		const CellGeometry &cell = kCells[i];
		ChipLayout &chip = layout.chips[i];
		chip.legend = cell.legend.toString();

		const QString rawLabel = i < labels.size() ? labels[i].trimmed() : QString();
		chip.bound = !rawLabel.isEmpty();
		chip.label = chip.bound ? rawLabel : QStringLiteral("\u2013");

		const double legendAdvance =
			chip.legend.isEmpty() ? 0.0 : legendMetrics.horizontalAdvance(chip.legend);
		const double spacing = chip.legend.isEmpty() || chip.label.isEmpty() ? 0.0 : layout.textGap;
		const QPointF center = mapPoint(layout.transform, cell.chipAnchor);

		if (cell.fixedPill)
		{
			chip.rect = mapRect(layout.transform, cell.chipAnchor, cell.maxChipWidthU, kPillHeightU);
		}
		else
		{
			const double desiredWidth =
				legendAdvance + spacing + labelMetrics.horizontalAdvance(chip.label) + 2.0 * layout.padX;
			const double chipWidth = std::min(desiredWidth, cell.maxChipWidthU * scale);
			chip.rect =
				QRectF(center.x() - chipWidth / 2.0, center.y() - chipHeight / 2.0, chipWidth, chipHeight);
		}

		const double labelAvailable = chip.rect.width() - 2.0 * layout.padX - legendAdvance - spacing;
		if (labelAvailable > 0.0 && labelMetrics.horizontalAdvance(chip.label) > labelAvailable)
		{
			chip.label = labelMetrics.elidedText(chip.label, Qt::ElideRight, labelAvailable);
		}
	}

	return layout;
}

ThumbstickDirection stickDirectionAt(const QPointF &point, const QPointF &center)
{
	const double dx = point.x() - center.x();
	const double dy = point.y() - center.y();
	if (std::abs(dx) >= std::abs(dy))
		return dx >= 0.0 ? ThumbstickDirection::Right : ThumbstickDirection::Left;
	return dy >= 0.0 ? ThumbstickDirection::Down : ThumbstickDirection::Up;
}

void drawChip(QPainter &painter,
			  const DiagramLayout &layout,
			  const ChipLayout &chip,
			  const QFontMetricsF &labelMetrics,
			  const QFontMetricsF &legendMetrics,
			  const QColor &baseColor,
			  const QColor &windowColor,
			  const QColor &textColor,
			  const QColor &highlightColor,
			  const QColor &highlightedTextColor,
			  double ratio,
			  bool selected)
{
	QColor fill = baseColor;
	QColor border = mixColor(baseColor, textColor, 0.24);
	QColor labelColor = textColor;
	QColor legendColor = mixColor(baseColor, textColor, 0.56);

	if (selected)
	{
		fill = highlightColor;
		border = mixColor(highlightColor, textColor, 0.18);
		labelColor = highlightedTextColor;
		legendColor = highlightedTextColor;
		legendColor.setAlphaF(0.82f);
	}
	else if (chip.bound)
	{
		fill = mixColor(baseColor, highlightColor, 0.15);
		border = mixColor(mixColor(baseColor, textColor, 0.24), highlightColor, 0.45);
		legendColor = mixColor(fill, textColor, 0.56);
	}
	else
	{
		fill = mixColor(baseColor, windowColor, 0.35);
		border = mixColor(fill, textColor, 0.22);
		labelColor = mixColor(fill, textColor, 0.48);
		legendColor = mixColor(fill, textColor, 0.48);
	}

	const double borderWidth = selected ? std::max(1.6, 2.0 * ratio) : std::max(1.0, 1.0 * ratio);
	const double radius = chip.rect.height() / 2.0;
	painter.setPen(QPen(border, borderWidth));
	painter.setBrush(fill);
	painter.drawRoundedRect(
		chip.rect.adjusted(borderWidth / 2.0, borderWidth / 2.0, -borderWidth / 2.0, -borderWidth / 2.0),
		radius,
		radius);

	const double legendWidth = chip.legend.isEmpty() ? 0.0 : legendMetrics.horizontalAdvance(chip.legend);
	const double labelWidth = labelMetrics.horizontalAdvance(chip.label);
	const double gap = chip.legend.isEmpty() || chip.label.isEmpty() ? 0.0 : layout.textGap;
	const double totalWidth = legendWidth + gap + labelWidth;
	double x = chip.rect.center().x() - totalWidth / 2.0;

	if (!chip.legend.isEmpty())
	{
		painter.setFont(layout.legendFont);
		painter.setPen(legendColor);
		painter.drawText(QRectF(x, chip.rect.top(), legendWidth, chip.rect.height()),
						 Qt::AlignVCenter | Qt::AlignLeft,
						 chip.legend);
		x += legendWidth + gap;
	}
	if (!chip.label.isEmpty())
	{
		painter.setFont(layout.labelFont);
		painter.setPen(labelColor);
		painter.drawText(QRectF(x, chip.rect.top(), labelWidth, chip.rect.height()),
						 Qt::AlignVCenter | Qt::AlignLeft,
						 chip.label);
	}
}
} // namespace

GamepadDiagram::GamepadDiagram(QWidget *parent) : QWidget(parent)
{
	QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);

	m_lightRenderer.load(QStringLiteral(":/diagrams/gamepad_light.svg"));
	m_nightRenderer.load(QStringLiteral(":/diagrams/gamepad_night.svg"));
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
	const int hintWidth = static_cast<int>(std::lround(kPreferredWidthPx));
	return QSize(hintWidth, heightForWidth(hintWidth));
}

bool GamepadDiagram::hasHeightForWidth() const
{
	return true;
}

int GamepadDiagram::heightForWidth(int width) const
{
	const double usableWidth = std::max(0.0, static_cast<double>(width) - 2.0 * kPaddingPx);
	const double scale = usableWidth / kCanvas.width();
	return static_cast<int>(std::ceil(kCanvas.height() * scale + 2.0 * kPaddingPx));
}

int GamepadDiagram::cellIndexAt(const QPointF &position) const
{
	const DiagramLayout layout = computeLayout(*this, m_labels);
	if (layout.transform.scale <= 0.0)
		return -1;

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		if (layout.chips[i].rect.contains(position))
			return static_cast<int>(i);
	}

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		const CellGeometry &cell = kCells[i];
		if (cell.controlShape != ControlShape::Circle)
			continue;
		const QPointF center = mapPoint(layout.transform, cell.controlCenter);
		const double radius = cell.controlRadius * layout.transform.scale;
		const double dx = position.x() - center.x();
		const double dy = position.y() - center.y();
		if (dx * dx + dy * dy <= radius * radius)
			return static_cast<int>(i);
	}

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		const CellGeometry &cell = kCells[i];
		if (cell.controlShape != ControlShape::Stick)
			continue;
		const QPointF center = mapPoint(layout.transform, cell.controlCenter);
		const double dx = position.x() - center.x();
		const double dy = position.y() - center.y();
		const double distance = std::hypot(dx, dy);
		const double inner = kStickKnobRadiusU * layout.transform.scale;
		const double outer = cell.controlRadius * layout.transform.scale;
		if (distance < inner || distance > outer)
			continue;
		if (stickDirectionAt(position, center) == cell.target.direction)
			return static_cast<int>(i);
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

	const DiagramLayout layout = computeLayout(*this, m_labels);
	const CanvasTransform &transform = layout.transform;
	const double scale = transform.scale;
	if (scale <= 0.0)
		return;

	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.setRenderHint(QPainter::TextAntialiasing, true);

	const QPalette pal = palette();
	const QColor windowColor = pal.color(QPalette::Window);
	const QColor baseColor = pal.color(QPalette::Base);
	const QColor textColor = pal.color(QPalette::Text);
	const QColor highlightColor = pal.color(QPalette::Highlight);
	const QColor highlightedTextColor = pal.color(QPalette::HighlightedText);
	const bool darkTheme = windowColor.lightnessF() < 0.45;
	QSvgRenderer &renderer = darkTheme ? m_nightRenderer : m_lightRenderer;
	if (renderer.isValid())
	{
		const QRectF canvasRect(mapPoint(transform, kCanvas.topLeft()),
								QSizeF(kCanvas.width() * scale, kCanvas.height() * scale));
		painter.save();
		painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
		renderer.render(&painter, canvasRect);
		painter.restore();
	}

	const double ratio = scale / kReferenceScale;
	const QFontMetricsF labelMetrics(layout.labelFont);
	const QFontMetricsF legendMetrics(layout.legendFont);

	if (m_selected)
	{
		for (const CellGeometry &cell : kCells)
		{
			if (!(*m_selected == cell.target) || cell.controlShape != ControlShape::Circle)
				continue;
			const QPointF center = mapPoint(transform, cell.controlCenter);
			const double radius = cell.controlRadius * scale + 4.0 * ratio;
			QColor ringFill = highlightColor;
			ringFill.setAlphaF(0.12f);
			painter.setPen(QPen(highlightColor, std::max(2.0, 2.6 * ratio)));
			painter.setBrush(ringFill);
			painter.drawEllipse(center, radius, radius);
			break;
		}
	}

	const std::size_t selectedIndex = [this]() -> std::size_t
	{
		if (!m_selected)
			return kCells.size();
		for (std::size_t i = 0; i < kCells.size(); ++i)
		{
			if (kCells[i].target == *m_selected)
				return i;
		}
		return kCells.size();
	}();

	const auto drawAt = [&](std::size_t index)
	{
		drawChip(painter,
				 layout,
				 layout.chips[index],
				 labelMetrics,
				 legendMetrics,
				 baseColor,
				 windowColor,
				 textColor,
				 highlightColor,
				 highlightedTextColor,
				 ratio,
				 index == selectedIndex);
	};

	for (std::size_t i = 0; i < kCells.size(); ++i)
	{
		if (i != selectedIndex)
			drawAt(i);
	}
	if (selectedIndex < kCells.size())
		drawAt(selectedIndex);
}
