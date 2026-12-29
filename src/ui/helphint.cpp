#include "helphint.hpp"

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
	setFocusPolicy(Qt::StrongFocus);
	setAccessibleName(tr("Help"));
	setStyleSheet(
		QStringLiteral("QToolButton { color: #555555; background-color: #f5f5f5; "
					   "border: 1px solid #b8b8b8; border-radius: 9px; padding: 0; "
					   "font-size: 11px; font-weight: 600; }"
					   "QToolButton:hover { background-color: #e9e9e9; border-color: #8a8a8a; }"));
	connect(this,
			&QToolButton::clicked,
			this,
			[this]()
			{
				if (!toolTip().isEmpty())
					QToolTip::showText(mapToGlobal(rect().bottomLeft()), toolTip(), this);
			});
}

void HelpHint::setHelpText(const QString &text)
{
	if (toolTip() == text)
		return;
	setToolTip(text);
	setAccessibleDescription(text);
}
