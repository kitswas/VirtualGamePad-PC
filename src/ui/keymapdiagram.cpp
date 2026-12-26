#include "keymapdiagram.hpp"

#include <QApplication>
#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHelpEvent>
#include <QInputMethod>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRectF>
#include <QSizePolicy>
#include <QStringList>
#include <QToolTip>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace
{
constexpr double kPaddingPx = 8.0;
constexpr double kPreferredScalePx = 24.0;
constexpr double kCanvasWidthU = 27.5;
constexpr double kCanvasHeightU = 6.5;
constexpr double kKeyboardWidthU = 22.5;
constexpr double kFaceInsetU = 0.03;
constexpr int kMinLabelFontPx = 7;
constexpr int kMaxLabelFontPx = 16;

struct GeometryEntry
{
	InputKind kind;
	quint16 keyUsage;
	MouseButton mouseButton;
	double x;
	double y;
	double w;
	double h;
	const char *legend;
};

// All positions are in key units: keyboard 22.5u x 6.5u, mouse 4u x 6.5u at x=23.5u.
// clang-format off
constexpr GeometryEntry kGeometry[] = {
	// Function row
	{InputKind::Key, 0x29, MouseButton::None, 0.0, 0.0, 1.0, 1.0, "Esc"},
	{InputKind::Key, 0x3A, MouseButton::None, 2.0, 0.0, 1.0, 1.0, "F1"},
	{InputKind::Key, 0x3B, MouseButton::None, 3.0, 0.0, 1.0, 1.0, "F2"},
	{InputKind::Key, 0x3C, MouseButton::None, 4.0, 0.0, 1.0, 1.0, "F3"},
	{InputKind::Key, 0x3D, MouseButton::None, 5.0, 0.0, 1.0, 1.0, "F4"},
	{InputKind::Key, 0x3E, MouseButton::None, 6.5, 0.0, 1.0, 1.0, "F5"},
	{InputKind::Key, 0x3F, MouseButton::None, 7.5, 0.0, 1.0, 1.0, "F6"},
	{InputKind::Key, 0x40, MouseButton::None, 8.5, 0.0, 1.0, 1.0, "F7"},
	{InputKind::Key, 0x41, MouseButton::None, 9.5, 0.0, 1.0, 1.0, "F8"},
	{InputKind::Key, 0x42, MouseButton::None, 11.0, 0.0, 1.0, 1.0, "F9"},
	{InputKind::Key, 0x43, MouseButton::None, 12.0, 0.0, 1.0, 1.0, "F10"},
	{InputKind::Key, 0x44, MouseButton::None, 13.0, 0.0, 1.0, 1.0, "F11"},
	{InputKind::Key, 0x45, MouseButton::None, 14.0, 0.0, 1.0, 1.0, "F12"},
	{InputKind::Key, 0x46, MouseButton::None, 15.25, 0.0, 1.0, 1.0, "PrtSc"},
	{InputKind::Key, 0x47, MouseButton::None, 16.25, 0.0, 1.0, 1.0, "ScrLk"},

	// Number row
	{InputKind::Key, 0x35, MouseButton::None, 0.0, 1.5, 1.0, 1.0, "`"},
	{InputKind::Key, 0x1E, MouseButton::None, 1.0, 1.5, 1.0, 1.0, "1"},
	{InputKind::Key, 0x1F, MouseButton::None, 2.0, 1.5, 1.0, 1.0, "2"},
	{InputKind::Key, 0x20, MouseButton::None, 3.0, 1.5, 1.0, 1.0, "3"},
	{InputKind::Key, 0x21, MouseButton::None, 4.0, 1.5, 1.0, 1.0, "4"},
	{InputKind::Key, 0x22, MouseButton::None, 5.0, 1.5, 1.0, 1.0, "5"},
	{InputKind::Key, 0x23, MouseButton::None, 6.0, 1.5, 1.0, 1.0, "6"},
	{InputKind::Key, 0x24, MouseButton::None, 7.0, 1.5, 1.0, 1.0, "7"},
	{InputKind::Key, 0x25, MouseButton::None, 8.0, 1.5, 1.0, 1.0, "8"},
	{InputKind::Key, 0x26, MouseButton::None, 9.0, 1.5, 1.0, 1.0, "9"},
	{InputKind::Key, 0x27, MouseButton::None, 10.0, 1.5, 1.0, 1.0, "0"},
	{InputKind::Key, 0x2D, MouseButton::None, 11.0, 1.5, 1.0, 1.0, "-"},
	{InputKind::Key, 0x2E, MouseButton::None, 12.0, 1.5, 1.0, 1.0, "="},
	{InputKind::Key, 0x2A, MouseButton::None, 13.0, 1.5, 2.0, 1.0, "Bksp"},

	// QWERTY row
	{InputKind::Key, 0x2B, MouseButton::None, 0.0, 2.5, 1.5, 1.0, "Tab"},
	{InputKind::Key, 0x14, MouseButton::None, 1.5, 2.5, 1.0, 1.0, "Q"},
	{InputKind::Key, 0x1A, MouseButton::None, 2.5, 2.5, 1.0, 1.0, "W"},
	{InputKind::Key, 0x08, MouseButton::None, 3.5, 2.5, 1.0, 1.0, "E"},
	{InputKind::Key, 0x15, MouseButton::None, 4.5, 2.5, 1.0, 1.0, "R"},
	{InputKind::Key, 0x17, MouseButton::None, 5.5, 2.5, 1.0, 1.0, "T"},
	{InputKind::Key, 0x1C, MouseButton::None, 6.5, 2.5, 1.0, 1.0, "Y"},
	{InputKind::Key, 0x18, MouseButton::None, 7.5, 2.5, 1.0, 1.0, "U"},
	{InputKind::Key, 0x0C, MouseButton::None, 8.5, 2.5, 1.0, 1.0, "I"},
	{InputKind::Key, 0x12, MouseButton::None, 9.5, 2.5, 1.0, 1.0, "O"},
	{InputKind::Key, 0x13, MouseButton::None, 10.5, 2.5, 1.0, 1.0, "P"},
	{InputKind::Key, 0x2F, MouseButton::None, 11.5, 2.5, 1.0, 1.0, "["},
	{InputKind::Key, 0x30, MouseButton::None, 12.5, 2.5, 1.0, 1.0, "]"},
	{InputKind::Key, 0x31, MouseButton::None, 13.5, 2.5, 1.5, 1.0, "\\"},

	// Home row
	{InputKind::Key, 0x39, MouseButton::None, 0.0, 3.5, 1.75, 1.0, "Caps"},
	{InputKind::Key, 0x04, MouseButton::None, 1.75, 3.5, 1.0, 1.0, "A"},
	{InputKind::Key, 0x16, MouseButton::None, 2.75, 3.5, 1.0, 1.0, "S"},
	{InputKind::Key, 0x07, MouseButton::None, 3.75, 3.5, 1.0, 1.0, "D"},
	{InputKind::Key, 0x09, MouseButton::None, 4.75, 3.5, 1.0, 1.0, "F"},
	{InputKind::Key, 0x0A, MouseButton::None, 5.75, 3.5, 1.0, 1.0, "G"},
	{InputKind::Key, 0x0B, MouseButton::None, 6.75, 3.5, 1.0, 1.0, "H"},
	{InputKind::Key, 0x0D, MouseButton::None, 7.75, 3.5, 1.0, 1.0, "J"},
	{InputKind::Key, 0x0E, MouseButton::None, 8.75, 3.5, 1.0, 1.0, "K"},
	{InputKind::Key, 0x0F, MouseButton::None, 9.75, 3.5, 1.0, 1.0, "L"},
	{InputKind::Key, 0x33, MouseButton::None, 10.75, 3.5, 1.0, 1.0, ";"},
	{InputKind::Key, 0x34, MouseButton::None, 11.75, 3.5, 1.0, 1.0, "'"},
	{InputKind::Key, 0x28, MouseButton::None, 12.75, 3.5, 2.25, 1.0, "Enter"},

	// Shift row (ISO: 1.25u left shift, 102nd key at 1.25u, Z still starts at 2.25u)
	{InputKind::Key, 0xE1, MouseButton::None, 0.0, 4.5, 1.25, 1.0, "Shift"},
	{InputKind::Key, 0x64, MouseButton::None, 1.25, 4.5, 1.0, 1.0, "\\"},
	{InputKind::Key, 0x1D, MouseButton::None, 2.25, 4.5, 1.0, 1.0, "Z"},
	{InputKind::Key, 0x1B, MouseButton::None, 3.25, 4.5, 1.0, 1.0, "X"},
	{InputKind::Key, 0x06, MouseButton::None, 4.25, 4.5, 1.0, 1.0, "C"},
	{InputKind::Key, 0x19, MouseButton::None, 5.25, 4.5, 1.0, 1.0, "V"},
	{InputKind::Key, 0x05, MouseButton::None, 6.25, 4.5, 1.0, 1.0, "B"},
	{InputKind::Key, 0x11, MouseButton::None, 7.25, 4.5, 1.0, 1.0, "N"},
	{InputKind::Key, 0x10, MouseButton::None, 8.25, 4.5, 1.0, 1.0, "M"},
	{InputKind::Key, 0x36, MouseButton::None, 9.25, 4.5, 1.0, 1.0, ","},
	{InputKind::Key, 0x37, MouseButton::None, 10.25, 4.5, 1.0, 1.0, "."},
	{InputKind::Key, 0x38, MouseButton::None, 11.25, 4.5, 1.0, 1.0, "/"},
	{InputKind::Key, 0xE5, MouseButton::None, 12.25, 4.5, 2.75, 1.0, "Shift"},

	// Bottom row
	{InputKind::Key, 0xE0, MouseButton::None, 0.0, 5.5, 1.25, 1.0, "Ctrl"},
	{InputKind::Key, 0xE3, MouseButton::None, 1.25, 5.5, 1.25, 1.0, "Win"},
	{InputKind::Key, 0xE2, MouseButton::None, 2.5, 5.5, 1.25, 1.0, "Alt"},
	{InputKind::Key, 0x2C, MouseButton::None, 3.75, 5.5, 6.25, 1.0, "Space"},
	{InputKind::Key, 0xE6, MouseButton::None, 10.0, 5.5, 1.25, 1.0, "Alt"},
	{InputKind::Key, 0xE7, MouseButton::None, 11.25, 5.5, 1.25, 1.0, "Win"},
	{InputKind::Key, 0x65, MouseButton::None, 12.5, 5.5, 1.25, 1.0, "Menu"},
	{InputKind::Key, 0xE4, MouseButton::None, 13.75, 5.5, 1.25, 1.0, "Ctrl"},

	// Navigation cluster
	{InputKind::Key, 0x49, MouseButton::None, 15.25, 1.5, 1.0, 1.0, "Ins"},
	{InputKind::Key, 0x4A, MouseButton::None, 16.25, 1.5, 1.0, 1.0, "Home"},
	{InputKind::Key, 0x4B, MouseButton::None, 17.25, 1.5, 1.0, 1.0, "PgUp"},
	{InputKind::Key, 0x4C, MouseButton::None, 15.25, 2.5, 1.0, 1.0, "Del"},
	{InputKind::Key, 0x4D, MouseButton::None, 16.25, 2.5, 1.0, 1.0, "End"},
	{InputKind::Key, 0x4E, MouseButton::None, 17.25, 2.5, 1.0, 1.0, "PgDn"},
	{InputKind::Key, 0x52, MouseButton::None, 16.25, 4.5, 1.0, 1.0, "Up"},
	{InputKind::Key, 0x50, MouseButton::None, 15.25, 5.5, 1.0, 1.0, "Left"},
	{InputKind::Key, 0x51, MouseButton::None, 16.25, 5.5, 1.0, 1.0, "Down"},
	{InputKind::Key, 0x4F, MouseButton::None, 17.25, 5.5, 1.0, 1.0, "Right"},

	// Numpad
	{InputKind::Key, 0x53, MouseButton::None, 18.5, 1.5, 1.0, 1.0, "Num"},
	{InputKind::Key, 0x54, MouseButton::None, 19.5, 1.5, 1.0, 1.0, "/"},
	{InputKind::Key, 0x55, MouseButton::None, 20.5, 1.5, 1.0, 1.0, "*"},
	{InputKind::Key, 0x56, MouseButton::None, 21.5, 1.5, 1.0, 1.0, "-"},
	{InputKind::Key, 0x5F, MouseButton::None, 18.5, 2.5, 1.0, 1.0, "7"},
	{InputKind::Key, 0x60, MouseButton::None, 19.5, 2.5, 1.0, 1.0, "8"},
	{InputKind::Key, 0x61, MouseButton::None, 20.5, 2.5, 1.0, 1.0, "9"},
	{InputKind::Key, 0x57, MouseButton::None, 21.5, 2.5, 1.0, 2.0, "+"},
	{InputKind::Key, 0x5C, MouseButton::None, 18.5, 3.5, 1.0, 1.0, "4"},
	{InputKind::Key, 0x5D, MouseButton::None, 19.5, 3.5, 1.0, 1.0, "5"},
	{InputKind::Key, 0x5E, MouseButton::None, 20.5, 3.5, 1.0, 1.0, "6"},
	{InputKind::Key, 0x59, MouseButton::None, 18.5, 4.5, 1.0, 1.0, "1"},
	{InputKind::Key, 0x5A, MouseButton::None, 19.5, 4.5, 1.0, 1.0, "2"},
	{InputKind::Key, 0x5B, MouseButton::None, 20.5, 4.5, 1.0, 1.0, "3"},
	{InputKind::Key, 0x58, MouseButton::None, 21.5, 4.5, 1.0, 2.0, "Enter"},
	{InputKind::Key, 0x62, MouseButton::None, 18.5, 5.5, 2.0, 1.0, "0"},
	{InputKind::Key, 0x63, MouseButton::None, 20.5, 5.5, 1.0, 1.0, "."},

	// Three-button mouse
	{InputKind::MouseButton, 0, MouseButton::Left, 23.5, 0.0, 1.35, 2.4, "L"},
	{InputKind::MouseButton, 0, MouseButton::Middle, 24.85, 0.0, 1.3, 2.4, "M"},
	{InputKind::MouseButton, 0, MouseButton::Right, 26.15, 0.0, 1.35, 2.4, "R"},
};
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

int geometryIndex(const InputBinding &hardware)
{
	for (std::size_t i = 0; i < std::size(kGeometry); ++i)
	{
		const GeometryEntry &entry = kGeometry[i];
		if (entry.kind != hardware.kind)
			continue;
		if (hardware.kind == InputKind::Key && entry.keyUsage == hardware.keyUsage)
			return static_cast<int>(i);
		if (hardware.kind == InputKind::MouseButton && entry.mouseButton == hardware.mouseButton)
			return static_cast<int>(i);
	}
	return -1;
}

struct LabelLayout
{
	QFont font;
	QStringList lines;
	double rowHeight = 0.0;
	int overflow = 0;
	bool fitsAll = false;
};

LabelLayout layoutLabels(const QStringList &labels, const QRectF &area, const QFont &baseFont)
{
	LabelLayout result;
	result.fitsAll = labels.isEmpty();
	if (labels.isEmpty() || area.width() <= 0.0 || area.height() <= 0.0)
		return result;

	for (int px = kMaxLabelFontPx; px >= kMinLabelFontPx; --px)
	{
		QFont font = baseFont;
		font.setPixelSize(px);
		const QFontMetricsF metrics(font);
		const double rowHeight = metrics.height();
		bool widthsFit = true;
		for (const QString &label : labels)
		{
			if (metrics.horizontalAdvance(label) > area.width())
			{
				widthsFit = false;
				break;
			}
		}
		if (widthsFit && rowHeight * static_cast<double>(labels.size()) <= area.height())
		{
			result.font = font;
			result.lines = labels;
			result.rowHeight = rowHeight;
			result.overflow = 0;
			result.fitsAll = true;
			return result;
		}
	}

	QFont font = baseFont;
	font.setPixelSize(kMinLabelFontPx);
	const QFontMetricsF metrics(font);
	result.font = font;
	result.rowHeight = metrics.height();
	result.fitsAll = false;

	const int capacity = static_cast<int>(std::floor(area.height() / result.rowHeight));
	if (capacity <= 0)
	{
		result.overflow = static_cast<int>(labels.size());
		return result;
	}

	QStringList fitting;
	for (const QString &label : labels)
	{
		if (metrics.horizontalAdvance(label) <= area.width())
			fitting.append(label);
	}

	const int shown = std::min(static_cast<int>(fitting.size()), capacity - 1);
	for (int i = 0; i < shown; ++i)
		result.lines.append(fitting.at(i));

	const int remaining = static_cast<int>(labels.size()) - shown;
	if (remaining > 0)
	{
		result.lines.append(QStringLiteral("+%1").arg(remaining));
		result.overflow = remaining;
	}
	return result;
}
} // namespace

KeymapDiagram::KeymapDiagram(QWidget *parent) : QWidget(parent)
{
	QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);

	m_groups.resize(std::size(kGeometry));
	refreshLegends();

	qApp->installEventFilter(this);
	if (QInputMethod *inputMethod = QGuiApplication::inputMethod())
		connect(inputMethod,
				&QInputMethod::localeChanged,
				this,
				[this]
				{
					refreshLegends();
				});
}

void KeymapDiagram::refreshLegends()
{
	m_layoutLegends.reload();
	m_legends.clear();
	m_legends.reserve(std::size(kGeometry));
	for (const GeometryEntry &entry : kGeometry)
	{
		const QString fallback = QString::fromUtf8(entry.legend);
		if (entry.kind == InputKind::Key)
			m_legends.push_back(m_layoutLegends.legendForUsage(entry.keyUsage, fallback));
		else
			m_legends.push_back(fallback);
	}
	update();
}

void KeymapDiagram::setSnapshot(KeymapDiagramSnapshot snapshot)
{
	m_selected = snapshot.selected;
	m_groups.assign(std::size(kGeometry), {});

	for (const KeymapDiagramItem &item : snapshot.items)
	{
		if (!item.hardware.isBound())
			continue;
		const int index = geometryIndex(item.hardware);
		if (index < 0)
			continue;
		m_groups[static_cast<std::size_t>(index)].items.push_back(item);
	}

	if (m_selected)
	{
		for (PositionGroup &group : m_groups)
		{
			for (const KeymapDiagramItem &item : group.items)
			{
				if (item.target == *m_selected)
				{
					group.selected = true;
					break;
				}
			}
		}
	}

	update();
}

QSize KeymapDiagram::sizeHint() const
{
	const int hintWidth =
		static_cast<int>(std::lround(kCanvasWidthU * kPreferredScalePx + 2.0 * kPaddingPx));
	return QSize(hintWidth, heightForWidth(hintWidth));
}

bool KeymapDiagram::hasHeightForWidth() const
{
	return true;
}

int KeymapDiagram::heightForWidth(int width) const
{
	const double usableWidth = std::max(0.0, static_cast<double>(width) - 2.0 * kPaddingPx);
	const double scale = usableWidth / kCanvasWidthU;
	return static_cast<int>(std::ceil(kCanvasHeightU * scale + 2.0 * kPaddingPx));
}

int KeymapDiagram::groupIndexAt(const QPointF &position) const
{
	const CanvasTransform transform = canvasTransform(size());
	for (std::size_t i = 0; i < std::size(kGeometry); ++i)
	{
		const GeometryEntry &entry = kGeometry[i];
		const QRectF cell(transform.originX + entry.x * transform.scale,
						  transform.originY + entry.y * transform.scale,
						  entry.w * transform.scale,
						  entry.h * transform.scale);
		if (cell.contains(position))
			return static_cast<int>(i);
	}
	return -1;
}

void KeymapDiagram::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton)
	{
		const int index = groupIndexAt(event->position());
		if (index >= 0 && static_cast<std::size_t>(index) < m_groups.size())
		{
			const PositionGroup &group = m_groups[static_cast<std::size_t>(index)];
			if (!group.items.empty())
			{
				std::size_t nextIndex = 0;
				if (m_selected)
				{
					for (std::size_t i = 0; i < group.items.size(); ++i)
					{
						if (group.items[i].target == *m_selected)
						{
							nextIndex = (i + 1) % group.items.size();
							break;
						}
					}
				}
				emit targetActivated(group.items[nextIndex].target);
				event->accept();
				return;
			}
		}
	}
	QWidget::mousePressEvent(event);
}

bool KeymapDiagram::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == qApp &&
		(event->type() == QEvent::ApplicationActivate || event->type() == QEvent::LocaleChange))
		refreshLegends();
	return QWidget::eventFilter(watched, event);
}

bool KeymapDiagram::event(QEvent *event)
{
	if (event->type() == QEvent::LocaleChange)
		refreshLegends();
	if (event->type() == QEvent::ToolTip)
	{
		const QHelpEvent *helpEvent = static_cast<QHelpEvent *>(event);
		const int index = groupIndexAt(helpEvent->pos());
		if (index >= 0 && static_cast<std::size_t>(index) < m_groups.size())
		{
			const std::vector<KeymapDiagramItem> &items = m_groups[static_cast<std::size_t>(index)].items;
			QStringList labels;
			for (const KeymapDiagramItem &item : items)
				labels.append(item.label);
			if (!labels.isEmpty())
			{
				QToolTip::showText(helpEvent->globalPos(), labels.join(QLatin1Char('\n')), this);
				return true;
			}
		}
		QToolTip::hideText();
		return true;
	}
	return QWidget::event(event);
}

void KeymapDiagram::paintEvent(QPaintEvent *event)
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

	painter.setPen(QPen(bodyBorder, bodyPenWidth));
	painter.setBrush(bodyFill);
	painter.drawRoundedRect(mapRect(0.0, 0.0, kKeyboardWidthU, kCanvasHeightU), 0.26 * scale, 0.26 * scale);

	const QRectF mouseBody = mapRect(23.5, 0.0, 4.0, kCanvasHeightU);
	painter.drawRoundedRect(mouseBody, 1.2 * scale, 1.2 * scale);

	const QFont baseFont = font();
	const QFont legendFontForMetrics = [&]()
	{
		QFont legendFont = baseFont;
		const int legendPx = std::clamp(static_cast<int>(std::lround(0.30 * scale)), 6, 12);
		legendFont.setPixelSize(legendPx);
		return legendFont;
	}();
	const QFontMetricsF legendMetrics(legendFontForMetrics);
	const double legendHeight = legendMetrics.height();

	for (std::size_t i = 0; i < std::size(kGeometry); ++i)
	{
		const GeometryEntry &entry = kGeometry[i];
		const QRectF cell = mapRect(entry.x, entry.y, entry.w, entry.h);
		const double inset = kFaceInsetU * scale;
		const QRectF face = cell.adjusted(inset, inset, -inset, -inset);
		if (face.width() <= 0.0 || face.height() <= 0.0)
			continue;

		const PositionGroup *group = i < m_groups.size() ? &m_groups[i] : nullptr;
		const bool hasItems = group && !group->items.empty();
		const bool selected = group && group->selected;

		QStringList labels;
		if (group)
		{
			for (const KeymapDiagramItem &item : group->items)
				labels.append(item.label);
		}

		QColor faceFill = baseColor;
		QColor faceBorder = faceBorderBase;
		if (selected)
		{
			faceFill = highlightColor;
			faceBorder = mixColor(highlightColor, textColor, 0.18);
		}
		else if (hasItems)
		{
			faceFill = mixColor(baseColor, highlightColor, 0.16);
			faceBorder = mixColor(faceBorderBase, highlightColor, 0.35);
		}

		const double borderWidth = selected ? std::max(1.6, 0.075 * scale) : std::max(1.0, 0.045 * scale);
		const double radius = entry.kind == InputKind::Key
								  ? std::min(0.12 * scale, 0.30 * face.height())
								  : std::min(0.28 * scale, 0.30 * std::min(face.width(), face.height()));

		painter.setPen(QPen(faceBorder, borderWidth));
		painter.setBrush(faceFill);
		painter.drawRoundedRect(face, radius, radius);

		const QString legend = m_legends[i];
		const double innerPad = std::max(1.0, 0.06 * scale);
		const QRectF inner = face.adjusted(innerPad, innerPad, -innerPad, -innerPad);
		if (inner.width() <= 0.0 || inner.height() <= 0.0)
			continue;

		const QColor actionColor = selected ? highlightedTextColor : textColor;
		QColor legendColor = selected ? highlightedTextColor : mixColor(faceFill, textColor, 0.48);
		if (selected)
			legendColor.setAlphaF(0.8f);

		painter.save();
		painter.setClipRect(inner);

		const QRectF legendArea(inner.left(), inner.bottom() - legendHeight, inner.width(), legendHeight);
		const QRectF innerWithLegend(inner.left(),
									 inner.top(),
									 inner.width(),
									 std::max(0.0, inner.height() - legendHeight));

		bool showLegend = !legend.isEmpty();
		QRectF labelArea = innerWithLegend;
		LabelLayout layout = layoutLabels(labels, innerWithLegend, baseFont);
		if (showLegend && !labels.isEmpty() && !layout.fitsAll)
		{
			showLegend = false;
			labelArea = inner;
			layout = layoutLabels(labels, inner, baseFont);
		}
		else if (labels.isEmpty())
		{
			showLegend = !legend.isEmpty();
			labelArea = inner;
		}

		if (showLegend)
		{
			painter.setFont(legendFontForMetrics);
			painter.setPen(legendColor);
			const QString legendText = legendMetrics.elidedText(legend, Qt::ElideRight, inner.width());
			painter.drawText(legendArea, Qt::AlignHCenter | Qt::AlignVCenter, legendText);
		}

		if (!layout.lines.isEmpty())
		{
			painter.setFont(layout.font);
			painter.setPen(actionColor);
			const double totalHeight = layout.rowHeight * static_cast<double>(layout.lines.size());
			double y = labelArea.top() + (labelArea.height() - totalHeight) / 2.0;
			for (const QString &line : layout.lines)
			{
				const QRectF lineRect(labelArea.left(), y, labelArea.width(), layout.rowHeight);
				painter.drawText(lineRect, Qt::AlignCenter, line);
				y += layout.rowHeight;
			}
		}

		painter.restore();
	}
}
