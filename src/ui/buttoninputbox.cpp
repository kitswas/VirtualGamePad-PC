#include "buttoninputbox.hpp"

#include "../settings/key_labels.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>

ButtonInputBox::ButtonInputBox(QWidget *parent) : QLineEdit(parent)
{
	setReadOnly(false);
	setClearButtonEnabled(true);
	setMinimumHeight(26);
	connect(this,
			&QLineEdit::textEdited,
			this,
			[this](const QString &text)
			{
				if (text.isEmpty())
					clearBinding();
			});
}

InputBinding ButtonInputBox::binding() const
{
	return m_binding;
}

void ButtonInputBox::setBinding(const InputBinding &binding)
{
	if (!(m_binding == binding))
	{
		m_binding = binding;
		updateDisplay();
	}
}

void ButtonInputBox::setLabels(const input_keys::KeyLabels *labels)
{
	m_labels = labels;
	updateDisplay();
}

void ButtonInputBox::updateDisplay()
{
	if (!m_binding.isBound())
	{
		m_binding = {};
		clear();
	}
	else
	{
		setText(m_labels ? m_labels->labelFor(m_binding) : input_keys::builtInLabel(m_binding));
	}
}

void ButtonInputBox::clearBinding()
{
	if (!m_binding.isBound() && text().isEmpty())
		return;
	m_binding = {};
	clear();
	emit bindingChanged(m_binding);
}

bool ButtonInputBox::event(QEvent *event)
{
	if (event->type() == QEvent::KeyPress)
	{
		auto *keyEvent = static_cast<QKeyEvent *>(event);
		switch (keyEvent->key())
		{
		case Qt::Key_Tab:
		case Qt::Key_Backtab:
		case Qt::Key_Escape:
			return QLineEdit::event(event);
		case Qt::Key_Backspace:
		case Qt::Key_Delete:
			clearBinding();
			return true;
		default:
			break;
		}
		if (text().isEmpty())
		{
			keyPressEvent(keyEvent);
			return true;
		}
		return true;
	}
	if (event->type() == QEvent::MouseButtonPress)
	{
		auto *mouseEvent = static_cast<QMouseEvent *>(event);
		if (text().isEmpty() && hasFocus())
		{
			mousePressEvent(mouseEvent);
			return true;
		}
		return QLineEdit::event(event);
	}
	return QLineEdit::event(event);
}

void ButtonInputBox::keyPressEvent(QKeyEvent *event)
{
	// Only capture key if field is empty
	if (!text().isEmpty())
	{
		qDebug() << "Ignoring key press - field not empty";
		return;
	}

	InputBinding binding = bindingFromQtKeyEvent(event->nativeVirtualKey(), event->nativeScanCode());
	if (!binding.isBound())
	{
		qWarning() << "Unsupported key event ignored";
		return;
	}

	m_binding = binding;
	qDebug() << "Key captured - Qt Key code:" << event->key() << "Native virtual key code"
			 << event->nativeVirtualKey() << "Native scan code" << event->nativeScanCode();

	updateDisplay();
	emit bindingChanged(m_binding);
}

void ButtonInputBox::mousePressEvent(QMouseEvent *event)
{
	// Only process mouse buttons when the field is empty
	if (text().isEmpty())
	{
		InputBinding binding = bindingFromQtMouseButton(event->button());
		if (!binding.isBound())
		{
			qDebug() << "Unsupported mouse button ignored:" << event->button();
			return;
		}
		m_binding = binding;
		updateDisplay();
		emit bindingChanged(m_binding);
	}

	// Always set focus when clicking on the field
	setFocus();
}
