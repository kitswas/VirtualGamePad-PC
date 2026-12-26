#pragma once

#include "../settings/gamepad_types.hpp"

#include <QPointF>
#include <QSize>
#include <QString>
#include <QSvgRenderer>
#include <QWidget>
#include <QtGlobal>
#include <optional>
#include <vector>

enum class ThumbstickDirection : quint8
{
	Up,
	Down,
	Left,
	Right
};

struct KeymapTarget
{
	enum class Kind : quint8
	{
		Button,
		ThumbstickDirection,
		Trigger
	};

	Kind kind = Kind::Button;
	GamepadButtons button = GamepadButtons_None;
	Thumbstick thumbstick = Thumbstick::Left;
	ThumbstickDirection direction = ThumbstickDirection::Up;
	Trigger trigger = Trigger::Left;

	static KeymapTarget forButton(GamepadButtons button)
	{
		KeymapTarget target;
		target.kind = Kind::Button;
		target.button = button;
		return target;
	}

	static KeymapTarget forThumbstick(Thumbstick thumbstick, ThumbstickDirection direction)
	{
		KeymapTarget target;
		target.kind = Kind::ThumbstickDirection;
		target.thumbstick = thumbstick;
		target.direction = direction;
		return target;
	}

	static KeymapTarget forTrigger(Trigger trigger)
	{
		KeymapTarget target;
		target.kind = Kind::Trigger;
		target.trigger = trigger;
		return target;
	}

	bool operator==(const KeymapTarget &) const = default;
};

struct GamepadDiagramItem
{
	KeymapTarget target;
	QString label;
};

struct GamepadDiagramSnapshot
{
	std::vector<GamepadDiagramItem> items;
	std::optional<KeymapTarget> selected;
};

class GamepadDiagram : public QWidget
{
	Q_OBJECT

  public:
	explicit GamepadDiagram(QWidget *parent = nullptr);

	void setSnapshot(GamepadDiagramSnapshot snapshot);
	QSize sizeHint() const override;
	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	bool event(QEvent *event) override;

  signals:
	void targetActivated(KeymapTarget target);

  protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;

  private:
	int cellIndexAt(const QPointF &position) const;

	QSvgRenderer m_lightRenderer;
	QSvgRenderer m_nightRenderer;
	std::optional<KeymapTarget> m_selected;
	std::vector<QString> m_labels;
};
