#pragma once

#include "../settings/input_types.hpp"
#include "../settings/key_legends.hpp"

#include <QPointF>
#include <QSize>
#include <QString>
#include <QWidget>
#include <cstdint>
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
	Thumbstick thumbstick = Thumbstick_Left;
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

struct KeymapDiagramItem
{
	KeymapTarget target;
	QString label;
	InputBinding hardware;
};

struct KeymapDiagramSnapshot
{
	std::vector<KeymapDiagramItem> items;
	std::optional<KeymapTarget> selected;
};

class KeymapDiagram : public QWidget
{
	Q_OBJECT

  public:
	explicit KeymapDiagram(QWidget *parent = nullptr);

	void setSnapshot(KeymapDiagramSnapshot snapshot);
	QSize sizeHint() const override;
	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	bool event(QEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

  signals:
	void targetActivated(KeymapTarget target);

  protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;

  private:
	struct PositionGroup
	{
		std::vector<KeymapDiagramItem> items;
		bool selected = false;
	};

	int groupIndexAt(const QPointF &position) const;
	void refreshLegends();

	std::optional<KeymapTarget> m_selected;
	std::vector<PositionGroup> m_groups;
	input_keys::LayoutLegends m_layoutLegends;
	std::vector<QString> m_legends;
};
