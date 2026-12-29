#include "helphint.hpp"

#include <QMouseEvent>
#include <QToolTip>

namespace
{
constexpr int kHelpHintSize = 18;
}

HelpHint::HelpHint(QWidget *parent) : QToolButton(parent)
{
	setText(QStringLiteral("?"));
	setFixedSize(kHelpHintSize, kHelpHintSize);
	setCursor(Qt::WhatsThisCursor);
	setAccessibleName(tr("Help"));
	setStyleSheet(
		QStringLiteral("QToolButton { color: #555555; background-color: #f5f5f5; "
					   "border: 1px solid #b8b8b8; border-radius: 9px; padding: 0; "
					   "font-size: 11px; font-weight: 600; }"
					   "QToolButton:hover { background-color: #e9e9e9; border-color: #8a8a8a; }"));
}

void HelpHint::setHelpText(const QString &text)
{
	if (toolTip() == text)
		return;
	setToolTip(text);
	setAccessibleDescription(text);
}

void HelpHint::mouseReleaseEvent(QMouseEvent *event)
{
	QToolButton::mouseReleaseEvent(event);
	if (event->button() == Qt::LeftButton && !toolTip().isEmpty())
		QToolTip::showText(event->globalPosition().toPoint(), toolTip(), this);
}
