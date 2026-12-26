// Prototype, not production code.
// Three variants of the Preferences > Keymap screen, switchable with the floating
// bottom bar (or --variant=A|B|C), hosted in the real Preferences shell at 960x900.
// A: Ryujinx split - compact grouped fields left, clean controller diagram right.
// B: Yuzu surround - stick/d-pad fields left, triggers above and view/menu below a
//    centered controller diagram, face/right-stick fields right.
// C: Diagram-first - large gamepad diagram with mapping labels on top, compact
//    grouped fields underneath.

#include "buttoninputbox.hpp"
#include "gamepaddiagram.hpp"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPushButton>
#include <QSizePolicy>
#include <QStyleFactory>
#include <QSvgRenderer>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>

namespace
{
constexpr double kFieldWidth = 104.0;
constexpr double kCleanPaddingPx = 8.0;
constexpr double kCleanReferenceScale = 0.50;
constexpr QRectF kCanvas(0.0, 0.0, 1470.0, 800.0);

struct SampleBinding
{
	KeymapTarget target;
	const char *label;
};

const std::array<SampleBinding, 24> kSamples = {{
	{KeymapTarget::forTrigger(Trigger::Left), "Left Shift"},
	{KeymapTarget::forTrigger(Trigger::Right), "Left Ctrl"},
	{KeymapTarget::forButton(GamepadButtons_LeftShoulder), "Left Click"},
	{KeymapTarget::forButton(GamepadButtons_RightShoulder), "Right Click"},
	{KeymapTarget::forButton(GamepadButtons_View), "Tab"},
	{KeymapTarget::forButton(GamepadButtons_Menu), "Menu"},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Up), "W"},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Down), "S"},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Left), "A"},
	{KeymapTarget::forThumbstick(Thumbstick::Left, ThumbstickDirection::Right), "D"},
	{KeymapTarget::forButton(GamepadButtons_LeftThumbstick), "Shift"},
	{KeymapTarget::forButton(GamepadButtons_DPadUp), "Up"},
	{KeymapTarget::forButton(GamepadButtons_DPadDown), "Down"},
	{KeymapTarget::forButton(GamepadButtons_DPadLeft), "Left"},
	{KeymapTarget::forButton(GamepadButtons_DPadRight), "Right"},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Up), "Up"},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Down), "Down"},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Left), "Left"},
	{KeymapTarget::forThumbstick(Thumbstick::Right, ThumbstickDirection::Right), "Right"},
	{KeymapTarget::forButton(GamepadButtons_RightThumbstick), "Ctrl"},
	{KeymapTarget::forButton(GamepadButtons_Y), "Ctrl"},
	{KeymapTarget::forButton(GamepadButtons_X), "Shift"},
	{KeymapTarget::forButton(GamepadButtons_B), "Right Click"},
	{KeymapTarget::forButton(GamepadButtons_A), "Enter"},
}};

QString sampleLabel(KeymapTarget target)
{
	for (const SampleBinding &sample : kSamples)
	{
		if (sample.target == target)
			return QString::fromUtf8(sample.label);
	}
	return {};
}

QWidget *makeField(KeymapTarget target, const std::function<void(KeymapTarget)> &onFocus = {})
{
	auto *field = new ButtonInputBox();
	field->setFixedWidth(static_cast<int>(kFieldWidth));
	field->setMinimumHeight(26);
	field->setClearButtonEnabled(true);
	QFont font = field->font();
	font.setPointSize(10);
	font.setBold(true);
	field->setFont(font);
	field->setBinding(keyBinding(0x04, sampleLabel(target)));
	if (onFocus)
	{
		QObject::connect(field,
						 &ButtonInputBox::focusReceived,
						 field,
						 [onFocus, target]()
						 {
							 onFocus(target);
						 });
	}
	return field;
}

QWidget *makeThreshold()
{
	auto *spin = new QDoubleSpinBox();
	spin->setFixedWidth(static_cast<int>(kFieldWidth));
	spin->setDecimals(0);
	spin->setRange(1.0, 100.0);
	spin->setValue(50.0);
	spin->setSuffix(QStringLiteral("%"));
	QFont font = spin->font();
	font.setPointSize(10);
	font.setBold(true);
	spin->setFont(font);
	return spin;
}

QCheckBox *makeCheckbox(const QString &text)
{
	auto *check = new QCheckBox(text);
	return check;
}

QWidget *makeSection(const QString &title,
					 const QList<QPair<QString, QWidget *>> &rows,
					 QWidget *footer = nullptr)
{
	auto *section = new QWidget();
	section->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
	auto *layout = new QVBoxLayout(section);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);

	auto *heading = new QLabel(title);
	QFont headingFont = heading->font();
	headingFont.setBold(true);
	heading->setFont(headingFont);
	layout->addWidget(heading);

	auto *grid = new QGridLayout();
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setHorizontalSpacing(8);
	grid->setVerticalSpacing(5);
	int row = 0;
	for (const auto &entry : rows)
	{
		auto *label = new QLabel(entry.first);
		label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		grid->addWidget(label, row, 0);
		grid->addWidget(entry.second, row, 1, Qt::AlignLeft | Qt::AlignVCenter);
		++row;
	}
	if (footer)
		grid->addWidget(footer, row, 0, 1, 2, Qt::AlignLeft);

	layout->addLayout(grid);
	return section;
}

QWidget *makeProfilesBar()
{
	auto *bar = new QWidget();
	auto *layout = new QHBoxLayout(bar);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);

	auto *label = new QLabel(QStringLiteral("Profile"));
	QFont font = label->font();
	font.setBold(true);
	label->setFont(font);
	auto *combo = new QComboBox();
	combo->addItem(QStringLiteral("Default"));
	combo->setMinimumWidth(180);
	combo->setMaximumWidth(260);
	auto *addButton = new QPushButton(QStringLiteral("New"));
	auto *deleteButton = new QPushButton(QStringLiteral("Delete"));
	layout->addWidget(label);
	layout->addWidget(combo);
	layout->addWidget(addButton);
	layout->addWidget(deleteButton);
	layout->addStretch(1);
	return bar;
}

QWidget *centered(QWidget *widget)
{
	auto *wrapper = new QWidget();
	auto *layout = new QHBoxLayout(wrapper);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addStretch(1);
	layout->addWidget(widget);
	layout->addStretch(1);
	return wrapper;
}

QFrame *makeSeparator()
{
	auto *line = new QFrame();
	line->setFrameShape(QFrame::VLine);
	line->setFrameShadow(QFrame::Plain);
	line->setStyleSheet(QStringLiteral("color: palette(mid);"));
	return line;
}

QWidget *makeColumn(const QList<QWidget *> &sections, int spacing = 14)
{
	auto *column = new QWidget();
	auto *layout = new QVBoxLayout(column);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(spacing);
	for (QWidget *section : sections)
		layout->addWidget(section);
	layout->addStretch(1);
	return column;
}

class CleanGamepadDiagram : public QWidget
{
  public:
	explicit CleanGamepadDiagram(QWidget *parent = nullptr) : QWidget(parent)
	{
		QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		policy.setHeightForWidth(true);
		setSizePolicy(policy);
		m_renderer.load(QStringLiteral(":/diagrams/gamepad.svg"));
		m_selected = KeymapTarget::forButton(GamepadButtons_A);
	}

	void setSelected(const KeymapTarget &target)
	{
		m_selected = target;
		update();
	}

	QSize sizeHint() const override
	{
		return QSize(520, heightForWidth(520));
	}

	bool hasHeightForWidth() const override
	{
		return true;
	}

	int heightForWidth(int width) const override
	{
		const double usable = std::max(0.0, static_cast<double>(width) - 2.0 * kCleanPaddingPx);
		const double scale = usable / kCanvas.width();
		return static_cast<int>(std::ceil(kCanvas.height() * scale + 2.0 * kCleanPaddingPx));
	}

  protected:
	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton)
		{
			if (std::optional<KeymapTarget> target = targetAt(event->position()))
			{
				m_selected = *target;
				update();
				event->accept();
				return;
			}
		}
		QWidget::mousePressEvent(event);
	}

	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		if (width() <= 0 || height() <= 0)
			return;

		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing, true);

		const double usableWidth = std::max(0.0, static_cast<double>(width()) - 2.0 * kCleanPaddingPx);
		const double usableHeight = std::max(0.0, static_cast<double>(height()) - 2.0 * kCleanPaddingPx);
		const double scale = std::min(usableWidth / kCanvas.width(), usableHeight / kCanvas.height());
		if (scale <= 0.0)
			return;
		const double originX = (static_cast<double>(width()) - kCanvas.width() * scale) / 2.0;
		const double originY = (static_cast<double>(height()) - kCanvas.height() * scale) / 2.0;

		const auto mapPoint = [&](const QPointF &point)
		{
			return QPointF(originX + point.x() * scale, originY + point.y() * scale);
		};
		const auto mapRect = [&](const QRectF &rect)
		{
			return QRectF(mapPoint(rect.topLeft()), mapPoint(rect.bottomRight()));
		};

		if (m_renderer.isValid())
		{
			const QRectF canvasRect(originX, originY, kCanvas.width() * scale, kCanvas.height() * scale);
			m_renderer.render(&painter, canvasRect);
		}

		const QColor highlight = palette().color(QPalette::Highlight);
		const double ratio = scale / kCleanReferenceScale;
		const auto drawRing = [&](const QPointF &center, double radius)
		{
			const QPointF mapped = mapPoint(center);
			const double mappedRadius = radius * scale + 4.0 * ratio;
			QColor fill = highlight;
			fill.setAlphaF(0.14f);
			painter.setPen(QPen(highlight, std::max(2.0, 2.8 * ratio)));
			painter.setBrush(fill);
			painter.drawEllipse(mapped, mappedRadius, mappedRadius);
		};
		const auto drawShape = [&](const QPainterPath &path)
		{
			QColor fill(Qt::white);
			fill.setAlphaF(0.24f);
			painter.setPen(QPen(highlight, std::max(2.2, 3.0 * ratio)));
			painter.setBrush(fill);
			painter.drawPath(path);
		};

		const KeymapTarget target = m_selected.value_or(KeymapTarget::forButton(GamepadButtons_None));
		if (m_selected && target.kind == KeymapTarget::Kind::Button)
		{
			switch (target.button)
			{
			case GamepadButtons_LeftShoulder:
			{
				const QRectF rect = mapRect(QRectF(495.0, 55.0, 230.0, 64.0));
				QPainterPath path;
				path.addRoundedRect(rect, rect.height() / 2.0, rect.height() / 2.0);
				drawShape(path);
				break;
			}
			case GamepadButtons_RightShoulder:
			{
				const QRectF rect = mapRect(QRectF(745.0, 55.0, 230.0, 64.0));
				QPainterPath path;
				path.addRoundedRect(rect, rect.height() / 2.0, rect.height() / 2.0);
				drawShape(path);
				break;
			}
			case GamepadButtons_LeftThumbstick:
				drawRing(QPointF(200.0, 190.0), 64.0);
				break;
			case GamepadButtons_RightThumbstick:
				drawRing(QPointF(1025.0, 610.0), 64.0);
				break;
			case GamepadButtons_View:
				drawRing(QPointF(610.0, 330.0), 48.0);
				break;
			case GamepadButtons_Menu:
				drawRing(QPointF(860.0, 330.0), 48.0);
				break;
			case GamepadButtons_DPadUp:
				drawRing(QPointF(520.0, 500.0), 60.0);
				break;
			case GamepadButtons_DPadDown:
				drawRing(QPointF(520.0, 680.0), 60.0);
				break;
			case GamepadButtons_DPadLeft:
				drawRing(QPointF(430.0, 590.0), 60.0);
				break;
			case GamepadButtons_DPadRight:
				drawRing(QPointF(610.0, 590.0), 60.0);
				break;
			case GamepadButtons_Y:
				drawRing(QPointF(1170.0, 105.0), 56.0);
				break;
			case GamepadButtons_X:
				drawRing(QPointF(1085.0, 190.0), 56.0);
				break;
			case GamepadButtons_B:
				drawRing(QPointF(1255.0, 190.0), 56.0);
				break;
			case GamepadButtons_A:
				drawRing(QPointF(1170.0, 275.0), 56.0);
				break;
			default:
				break;
			}
		}
		else if (m_selected && target.kind == KeymapTarget::Kind::Trigger)
		{
			const QRectF rect = target.trigger == Trigger::Left ? QRectF(44.0, 616.0, 136.0, 136.0)
																: QRectF(1290.0, 616.0, 136.0, 136.0);
			const double chamfer = 56.0;
			QPainterPath path;
			if (target.trigger == Trigger::Left)
			{
				path.moveTo(mapPoint(QPointF(rect.left(), rect.top())));
				path.lineTo(mapPoint(QPointF(rect.right() - chamfer, rect.top())));
				path.lineTo(mapPoint(QPointF(rect.right(), rect.top() + chamfer)));
				path.lineTo(mapPoint(QPointF(rect.right(), rect.bottom())));
				path.lineTo(mapPoint(QPointF(rect.left(), rect.bottom())));
			}
			else
			{
				path.moveTo(mapPoint(QPointF(rect.right(), rect.top())));
				path.lineTo(mapPoint(QPointF(rect.left() + chamfer, rect.top())));
				path.lineTo(mapPoint(QPointF(rect.left(), rect.top() + chamfer)));
				path.lineTo(mapPoint(QPointF(rect.left(), rect.bottom())));
				path.lineTo(mapPoint(QPointF(rect.right(), rect.bottom())));
			}
			path.closeSubpath();
			drawShape(path);
		}
		else if (m_selected && target.kind == KeymapTarget::Kind::ThumbstickDirection)
		{
			const bool left = target.thumbstick == Thumbstick::Left;
			const QPointF center = left ? QPointF(200.0, 190.0) : QPointF(1025.0, 610.0);
			const double outer = left ? 160.0 : 150.0;
			drawRing(center, outer);
			const double rim = (64.0 + outer) / 2.0;
			QPointF tip;
			QPointF baseA;
			QPointF baseB;
			const double half = 13.0;
			const double length = 18.0;
			switch (target.direction)
			{
			case ThumbstickDirection::Up:
				tip = center + QPointF(0.0, -rim - length / 2.0);
				baseA = center + QPointF(-half, -rim + length / 2.0);
				baseB = center + QPointF(half, -rim + length / 2.0);
				break;
			case ThumbstickDirection::Down:
				tip = center + QPointF(0.0, rim + length / 2.0);
				baseA = center + QPointF(-half, rim - length / 2.0);
				baseB = center + QPointF(half, rim - length / 2.0);
				break;
			case ThumbstickDirection::Left:
				tip = center + QPointF(-rim - length / 2.0, 0.0);
				baseA = center + QPointF(-rim + length / 2.0, -half);
				baseB = center + QPointF(-rim + length / 2.0, half);
				break;
			case ThumbstickDirection::Right:
				tip = center + QPointF(rim + length / 2.0, 0.0);
				baseA = center + QPointF(rim - length / 2.0, -half);
				baseB = center + QPointF(rim - length / 2.0, half);
				break;
			}
			painter.setPen(Qt::NoPen);
			painter.setBrush(highlight);
			painter.drawPolygon(QPolygonF({mapPoint(tip), mapPoint(baseA), mapPoint(baseB)}));
		}

		QFont labelFont = font();
		labelFont.setBold(true);
		labelFont.setPixelSize(std::clamp(static_cast<int>(std::lround(10.0 * ratio)), 7, 14));
		painter.setFont(labelFont);
		painter.setPen(Qt::white);
		painter.drawText(mapRect(QRectF(495.0, 55.0, 230.0, 64.0)), Qt::AlignCenter, QStringLiteral("LB"));
		painter.drawText(mapRect(QRectF(745.0, 55.0, 230.0, 64.0)), Qt::AlignCenter, QStringLiteral("RB"));
		painter.drawText(mapRect(QRectF(44.0, 616.0, 136.0, 136.0)), Qt::AlignCenter, QStringLiteral("LT"));
		painter.drawText(mapRect(QRectF(1290.0, 616.0, 136.0, 136.0)),
						 Qt::AlignCenter,
						 QStringLiteral("RT"));
	}

  private:
	std::optional<KeymapTarget> targetAt(const QPointF &position) const
	{
		const double usableWidth = std::max(0.0, static_cast<double>(width()) - 2.0 * kCleanPaddingPx);
		const double usableHeight = std::max(0.0, static_cast<double>(height()) - 2.0 * kCleanPaddingPx);
		const double scale = std::min(usableWidth / kCanvas.width(), usableHeight / kCanvas.height());
		if (scale <= 0.0)
			return std::nullopt;
		const double originX = (static_cast<double>(width()) - kCanvas.width() * scale) / 2.0;
		const double originY = (static_cast<double>(height()) - kCanvas.height() * scale) / 2.0;
		const double cx = (position.x() - originX) / scale;
		const double cy = (position.y() - originY) / scale;

		for (const SampleBinding &sample : kSamples)
		{
			const KeymapTarget &target = sample.target;
			if (target.kind == KeymapTarget::Kind::Button)
			{
				QPointF center;
				double radius = 0.0;
				switch (target.button)
				{
				case GamepadButtons_Y:
					center = {1170.0, 105.0};
					radius = 56.0;
					break;
				case GamepadButtons_X:
					center = {1085.0, 190.0};
					radius = 56.0;
					break;
				case GamepadButtons_B:
					center = {1255.0, 190.0};
					radius = 56.0;
					break;
				case GamepadButtons_A:
					center = {1170.0, 275.0};
					radius = 56.0;
					break;
				case GamepadButtons_DPadUp:
					center = {520.0, 500.0};
					radius = 60.0;
					break;
				case GamepadButtons_DPadDown:
					center = {520.0, 680.0};
					radius = 60.0;
					break;
				case GamepadButtons_DPadLeft:
					center = {430.0, 590.0};
					radius = 60.0;
					break;
				case GamepadButtons_DPadRight:
					center = {610.0, 590.0};
					radius = 60.0;
					break;
				case GamepadButtons_View:
					center = {610.0, 330.0};
					radius = 48.0;
					break;
				case GamepadButtons_Menu:
					center = {860.0, 330.0};
					radius = 48.0;
					break;
				case GamepadButtons_LeftThumbstick:
					center = {200.0, 190.0};
					radius = 64.0;
					break;
				case GamepadButtons_RightThumbstick:
					center = {1025.0, 610.0};
					radius = 64.0;
					break;
				case GamepadButtons_LeftShoulder:
					if (QRectF(495.0, 55.0, 230.0, 64.0).contains(QPointF(cx, cy)))
						return target;
					continue;
				case GamepadButtons_RightShoulder:
					if (QRectF(745.0, 55.0, 230.0, 64.0).contains(QPointF(cx, cy)))
						return target;
					continue;
				default:
					continue;
				}
				if (std::hypot(cx - center.x(), cy - center.y()) <= radius)
					return target;
			}
			else if (target.kind == KeymapTarget::Kind::Trigger)
			{
				const QRectF rect = target.trigger == Trigger::Left ? QRectF(44.0, 616.0, 136.0, 136.0)
																	: QRectF(1290.0, 616.0, 136.0, 136.0);
				if (rect.contains(QPointF(cx, cy)))
					return target;
			}
			else if (target.kind == KeymapTarget::Kind::ThumbstickDirection)
			{
				const bool left = target.thumbstick == Thumbstick::Left;
				const QPointF center = left ? QPointF(200.0, 190.0) : QPointF(1025.0, 610.0);
				const double outer = left ? 160.0 : 150.0;
				const double dx = cx - center.x();
				const double dy = cy - center.y();
				const double distance = std::hypot(dx, dy);
				if (distance < 64.0 || distance > outer)
					continue;
				ThumbstickDirection direction;
				if (std::abs(dx) >= std::abs(dy))
					direction = dx >= 0.0 ? ThumbstickDirection::Right : ThumbstickDirection::Left;
				else
					direction = dy >= 0.0 ? ThumbstickDirection::Down : ThumbstickDirection::Up;
				if (direction == target.direction)
					return target;
			}
		}
		return std::nullopt;
	}

	QSvgRenderer m_renderer;
	std::optional<KeymapTarget> m_selected;
};

QWidget *makeStickSection(const QString &title,
						  Thumbstick stick,
						  const std::function<void(KeymapTarget)> &onFocus,
						  QCheckBox *checkbox)
{
	const auto dir = [stick](ThumbstickDirection direction)
	{
		return KeymapTarget::forThumbstick(stick, direction);
	};
	return makeSection(
		title,
		{
			{QStringLiteral("Up"), makeField(dir(ThumbstickDirection::Up), onFocus)},
			{QStringLiteral("Down"), makeField(dir(ThumbstickDirection::Down), onFocus)},
			{QStringLiteral("Left"), makeField(dir(ThumbstickDirection::Left), onFocus)},
			{QStringLiteral("Right"), makeField(dir(ThumbstickDirection::Right), onFocus)},
			{QStringLiteral("Long press"),
			 makeField(KeymapTarget::forButton(stick == Thumbstick::Left ? GamepadButtons_LeftThumbstick
																		 : GamepadButtons_RightThumbstick),
					   onFocus)},
		},
		checkbox);
}

QWidget *makeButtonSection(const QList<GamepadButtons> &buttons,
						   const std::function<void(KeymapTarget)> &onFocus)
{
	QList<QPair<QString, QWidget *>> rows;
	for (GamepadButtons button : buttons)
	{
		QString label;
		switch (button)
		{
		case GamepadButtons_A:
			label = QStringLiteral("A");
			break;
		case GamepadButtons_B:
			label = QStringLiteral("B");
			break;
		case GamepadButtons_X:
			label = QStringLiteral("X");
			break;
		case GamepadButtons_Y:
			label = QStringLiteral("Y");
			break;
		case GamepadButtons_View:
			label = QStringLiteral("View");
			break;
		case GamepadButtons_Menu:
			label = QStringLiteral("Menu");
			break;
		default:
			break;
		}
		rows.push_back({label, makeField(KeymapTarget::forButton(button), onFocus)});
	}
	return makeSection(QStringLiteral("Buttons"), rows);
}

QWidget *makeDpadSection(const std::function<void(KeymapTarget)> &onFocus)
{
	return makeSection(
		QStringLiteral("D-Pad"),
		{
			{QStringLiteral("Up"), makeField(KeymapTarget::forButton(GamepadButtons_DPadUp), onFocus)},
			{QStringLiteral("Down"), makeField(KeymapTarget::forButton(GamepadButtons_DPadDown), onFocus)},
			{QStringLiteral("Left"), makeField(KeymapTarget::forButton(GamepadButtons_DPadLeft), onFocus)},
			{QStringLiteral("Right"),
			 makeField(KeymapTarget::forButton(GamepadButtons_DPadRight), onFocus)},
		});
}

QWidget *makeTriggerSection(const std::function<void(KeymapTarget)> &onFocus)
{
	return makeSection(
		QStringLiteral("Triggers"),
		{
			{QStringLiteral("Left Button"), makeField(KeymapTarget::forTrigger(Trigger::Left), onFocus)},
			{QStringLiteral("Left Threshold"), makeThreshold()},
			{QStringLiteral("Right Button"), makeField(KeymapTarget::forTrigger(Trigger::Right), onFocus)},
			{QStringLiteral("Right Threshold"), makeThreshold()},
		});
}

QWidget *buildVariantA()
{
	auto *page = new QWidget();
	auto *root = new QVBoxLayout(page);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(8);
	root->addWidget(makeProfilesBar());

	auto *diagram = new CleanGamepadDiagram();
	auto onFocus = [diagram](KeymapTarget target)
	{
		diagram->setSelected(target);
	};

	auto *buttons = makeButtonSection({GamepadButtons_A,
									   GamepadButtons_B,
									   GamepadButtons_X,
									   GamepadButtons_Y,
									   GamepadButtons_View,
									   GamepadButtons_Menu},
									  onFocus);
	auto *dpad = makeDpadSection(onFocus);
	auto *triggers = makeTriggerSection(onFocus);
	auto *leftStick = makeStickSection(QStringLiteral("Left Stick"),
									   Thumbstick::Left,
									   onFocus,
									   makeCheckbox(QStringLiteral("Use as Mouse Movement")));
	auto *rightStick = makeStickSection(QStringLiteral("Right Stick"),
										Thumbstick::Right,
										onFocus,
										makeCheckbox(QStringLiteral("Use as Mouse Movement")));

	auto *content = new QHBoxLayout();
	content->setContentsMargins(0, 0, 0, 0);
	content->setSpacing(12);
	content->addWidget(makeColumn({buttons, dpad, triggers}));
	content->addWidget(makeSeparator());
	content->addWidget(makeColumn({leftStick, rightStick}));

	auto *diagramWrap = new QWidget();
	auto *diagramLayout = new QVBoxLayout(diagramWrap);
	diagramLayout->setContentsMargins(8, 0, 0, 0);
	diagramLayout->addStretch(1);
	diagramLayout->addWidget(diagram);
	diagramLayout->addStretch(1);
	content->addWidget(diagramWrap, 1);
	root->addLayout(content, 1);
	return page;
}

QWidget *buildVariantB()
{
	auto *page = new QWidget();
	auto *root = new QVBoxLayout(page);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(8);
	root->addWidget(makeProfilesBar());

	auto *diagram = new CleanGamepadDiagram();
	auto onFocus = [diagram](KeymapTarget target)
	{
		diagram->setSelected(target);
	};

	auto *leftStick = makeStickSection(QStringLiteral("Left Stick"),
									   Thumbstick::Left,
									   onFocus,
									   makeCheckbox(QStringLiteral("Use as Mouse Movement")));
	auto *dpad = makeDpadSection(onFocus);
	auto *triggers = makeTriggerSection(onFocus);
	auto *viewMenu = makeButtonSection({GamepadButtons_View, GamepadButtons_Menu}, onFocus);
	auto *face = makeButtonSection({GamepadButtons_A, GamepadButtons_B, GamepadButtons_X, GamepadButtons_Y},
								   onFocus);
	auto *rightStick = makeStickSection(QStringLiteral("Right Stick"),
										Thumbstick::Right,
										onFocus,
										makeCheckbox(QStringLiteral("Use as Mouse Movement")));

	auto *leftColumn = makeColumn({leftStick, dpad});
	auto *rightColumn = makeColumn({face, rightStick});

	auto *center = new QWidget();
	auto *centerLayout = new QVBoxLayout(center);
	centerLayout->setContentsMargins(8, 0, 8, 0);
	centerLayout->setSpacing(8);
	centerLayout->addWidget(centered(triggers));
	centerLayout->addWidget(diagram, 1);
	centerLayout->addWidget(centered(viewMenu));

	auto *content = new QHBoxLayout();
	content->setContentsMargins(0, 0, 0, 0);
	content->setSpacing(10);
	content->addWidget(leftColumn);
	content->addWidget(makeSeparator());
	content->addWidget(center, 1);
	content->addWidget(makeSeparator());
	content->addWidget(rightColumn);
	root->addLayout(content, 1);
	return page;
}

GamepadDiagramSnapshot sampleSnapshot()
{
	GamepadDiagramSnapshot snapshot;
	snapshot.selected = KeymapTarget::forButton(GamepadButtons_A);
	for (const SampleBinding &sample : kSamples)
		snapshot.items.push_back({sample.target, QString::fromUtf8(sample.label)});
	return snapshot;
}

QWidget *buildVariantC()
{
	auto *page = new QWidget();
	auto *root = new QVBoxLayout(page);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(6);
	root->addWidget(makeProfilesBar());

	auto *diagram = new GamepadDiagram();
	diagram->setSnapshot(sampleSnapshot());
	const int diagramWidth = 560;
	diagram->setFixedSize(diagramWidth, diagram->heightForWidth(diagramWidth));
	auto *diagramRow = new QHBoxLayout();
	diagramRow->addStretch(1);
	diagramRow->addWidget(diagram);
	diagramRow->addStretch(1);
	root->addLayout(diagramRow);

	const auto onFocus = [](KeymapTarget)
	{
	};

	auto *buttons = makeButtonSection({GamepadButtons_A,
									   GamepadButtons_B,
									   GamepadButtons_X,
									   GamepadButtons_Y,
									   GamepadButtons_View,
									   GamepadButtons_Menu},
									  onFocus);
	auto *triggers = makeTriggerSection(onFocus);
	auto *leftStick = makeStickSection(QStringLiteral("Left Stick"),
									   Thumbstick::Left,
									   onFocus,
									   makeCheckbox(QStringLiteral("Mouse movement")));
	auto *rightStick = makeStickSection(QStringLiteral("Right Stick"),
										Thumbstick::Right,
										onFocus,
										makeCheckbox(QStringLiteral("Mouse movement")));
	auto *dpad = makeDpadSection(onFocus);

	auto *content = new QHBoxLayout();
	content->setContentsMargins(0, 0, 0, 0);
	content->setSpacing(14);
	content->addWidget(makeColumn({buttons, triggers}, 10));
	content->addWidget(makeSeparator());
	content->addWidget(makeColumn({leftStick}, 10));
	content->addWidget(makeSeparator());
	content->addWidget(makeColumn({rightStick, dpad}, 10));
	content->addStretch(1);
	root->addLayout(content, 1);
	return page;
}

QString variantName(const QString &key)
{
	if (key == QLatin1String("A"))
		return QStringLiteral("Ryujinx split");
	if (key == QLatin1String("B"))
		return QStringLiteral("Yuzu surround");
	if (key == QLatin1String("C"))
		return QStringLiteral("Diagram-first");
	return QStringLiteral("Ryujinx split");
}

class PrototypeWindow : public QWidget
{
  public:
	PrototypeWindow(const QString &initialVariant) : m_variant(initialVariant)
	{
		setWindowTitle(QStringLiteral("Virtual Gamepad - Preferences (Prototype)"));
		resize(960, 900);

		auto *root = new QVBoxLayout(this);
		m_tabs = new QTabWidget();
		m_tabs->setTabPosition(QTabWidget::West);

		auto *generalTab = new QWidget();
		auto *generalLayout = new QVBoxLayout(generalTab);
		generalLayout->addWidget(new QLabel(QStringLiteral("General settings")));
		generalLayout->addStretch(1);
		m_tabs->addTab(generalTab, QStringLiteral("General"));

		m_keymapPage = new QWidget();
		m_keymapLayout = new QVBoxLayout(m_keymapPage);
		m_keymapLayout->setContentsMargins(0, 0, 0, 68);
		m_tabs->addTab(m_keymapPage, QStringLiteral("Keymap"));
		m_tabs->setCurrentWidget(m_keymapPage);

		root->addWidget(m_tabs, 1);

		auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Ok |
											   QDialogButtonBox::Cancel | QDialogButtonBox::Help);
		buttonBox->setCenterButtons(true);
		root->addWidget(buttonBox);

		m_switcher = new QFrame(this);
		m_switcher->setObjectName(QStringLiteral("prototypeSwitcher"));
		m_switcher->setStyleSheet(QStringLiteral(
			"QFrame#prototypeSwitcher { background: rgba(24, 24, 28, 235); border-radius: 18px; }"
			"QLabel#prototypeSwitcherLabel { color: white; font-weight: 600; padding: 0 10px; }"
			"QPushButton#prototypeSwitcherButton { color: white; background: transparent; border: none;"
			" font-size: 16px; padding: 4px 10px; }"
			"QPushButton#prototypeSwitcherButton:hover { background: rgba(255,255,255,40); border-radius: 14px; }"));
		auto *switcherLayout = new QHBoxLayout(m_switcher);
		switcherLayout->setContentsMargins(8, 4, 8, 4);
		switcherLayout->setSpacing(4);
		auto *prev = new QPushButton(QStringLiteral("\u2190"));
		prev->setObjectName(QStringLiteral("prototypeSwitcherButton"));
		prev->setFlat(true);
		auto *next = new QPushButton(QStringLiteral("\u2192"));
		next->setObjectName(QStringLiteral("prototypeSwitcherButton"));
		next->setFlat(true);
		m_switcherLabel = new QLabel();
		m_switcherLabel->setObjectName(QStringLiteral("prototypeSwitcherLabel"));
		switcherLayout->addWidget(prev);
		switcherLayout->addWidget(m_switcherLabel);
		switcherLayout->addWidget(next);
		QObject::connect(prev,
						 &QPushButton::clicked,
						 [this]
						 {
							 cycle(-1);
						 });
		QObject::connect(next,
						 &QPushButton::clicked,
						 [this]
						 {
							 cycle(1);
						 });

		qApp->installEventFilter(this);
		applyVariant();
		m_switcher->raise();
	}

	~PrototypeWindow() override
	{
		qApp->removeEventFilter(this);
	}

  protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		positionSwitcher();
	}

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::KeyPress)
		{
			auto *keyEvent = static_cast<QKeyEvent *>(event);
			if (keyEvent->key() == Qt::Key_Left || keyEvent->key() == Qt::Key_Right)
			{
				QWidget *focus = QApplication::focusWidget();
				const bool editing = qobject_cast<QLineEdit *>(focus) ||
									 qobject_cast<QAbstractSpinBox *>(focus) ||
									 qobject_cast<QComboBox *>(focus);
				if (!editing && keyEvent->modifiers() == Qt::NoModifier)
				{
					cycle(keyEvent->key() == Qt::Key_Left ? -1 : 1);
					return true;
				}
			}
		}
		return QWidget::eventFilter(watched, event);
	}

  private:
	void applyVariant()
	{
		if (m_content)
		{
			m_keymapLayout->removeWidget(m_content);
			delete m_content;
		}
		if (m_variant == QLatin1String("B"))
			m_content = buildVariantB();
		else if (m_variant == QLatin1String("C"))
			m_content = buildVariantC();
		else
		{
			m_variant = QStringLiteral("A");
			m_content = buildVariantA();
		}
		m_keymapLayout->addWidget(m_content);
		m_switcherLabel->setText(m_variant + QStringLiteral("  \u00b7  ") + variantName(m_variant));
		m_switcher->adjustSize();
		positionSwitcher();
	}

	void cycle(int delta)
	{
		static const std::array<QString, 3> order = {QStringLiteral("A"),
													 QStringLiteral("B"),
													 QStringLiteral("C")};
		int index = 0;
		for (int i = 0; i < static_cast<int>(order.size()); ++i)
		{
			if (order[static_cast<std::size_t>(i)] == m_variant)
				index = i;
		}
		index = (index + delta + static_cast<int>(order.size())) % static_cast<int>(order.size());
		m_variant = order[static_cast<std::size_t>(index)];
		applyVariant();
	}

	void positionSwitcher()
	{
		if (!m_switcher)
			return;
		m_switcher->adjustSize();
		const int x = (width() - m_switcher->width()) / 2;
		const int y = height() - m_switcher->height() - 60;
		m_switcher->move(std::max(0, x), std::max(0, y));
		m_switcher->raise();
	}

	QString m_variant;
	QTabWidget *m_tabs = nullptr;
	QWidget *m_keymapPage = nullptr;
	QVBoxLayout *m_keymapLayout = nullptr;
	QWidget *m_content = nullptr;
	QFrame *m_switcher = nullptr;
	QLabel *m_switcherLabel = nullptr;
};
} // namespace

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
	QApplication::setStyle(QStyleFactory::create("Fusion"));

	QString variant = QStringLiteral("A");
	QString screenshot;
	for (int i = 1; i < argc; ++i)
	{
		const QString arg = QString::fromLocal8Bit(argv[i]);
		if (arg.startsWith(QLatin1String("--variant=")))
			variant = arg.mid(10).toUpper();
		else if (arg.startsWith(QLatin1String("--screenshot=")))
			screenshot = arg.mid(13);
	}

	PrototypeWindow window(variant);
	window.show();
	if (!screenshot.isEmpty())
	{
		QTimer::singleShot(250,
						   [&]()
						   {
							   window.grab().save(screenshot);
							   app.quit();
						   });
	}
	return app.exec();
}
