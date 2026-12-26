#include "buttoninputbox.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>

ButtonInputBox::ButtonInputBox(QWidget *parent) : QLineEdit(parent)
{
	setReadOnly(false);
	setClearButtonEnabled(true);
	setMinimumHeight(26);
}

InputBinding ButtonInputBox::binding() const
{
	return m_binding;
}

void ButtonInputBox::setBinding(const InputBinding &binding)
{
	if (m_binding.kind != binding.kind || m_binding.keyUsage != binding.keyUsage ||
		m_binding.mouseButton != binding.mouseButton || m_binding.displayName != binding.displayName)
	{
		m_binding = binding;
		updateDisplay();
		emit bindingChanged();
	}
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
		setText(m_binding.displayName);
	}
}

bool ButtonInputBox::event(QEvent *event)
{
	// Check for clear button click
	if (event->type() == QEvent::MouseButtonRelease)
	{
		QMouseEvent const *mouseEvent = static_cast<QMouseEvent *>(event);
		// Check if click is in the clear button area
		if (!text().isEmpty() && mouseEvent->pos().x() > width() - 20)
		{
			const bool hadBinding = m_binding.kind != InputKind::None || m_binding.keyUsage != 0 ||
									m_binding.mouseButton != MouseButton::None ||
									!m_binding.displayName.isEmpty();
			clear();
			m_binding = {};
			if (hadBinding)
				emit bindingChanged();
			return true;
		}
	}
	else if (event->type() == QEvent::KeyPress)
	{
		keyPressEvent(static_cast<QKeyEvent *>(event));
		return true;
	}
	else if (event->type() == QEvent::MouseButtonPress)
	{
		mousePressEvent(static_cast<QMouseEvent *>(event));
		return true;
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

	QString displayName = QKeySequence(event->key()).toString(QKeySequence::PortableText);
	InputBinding binding =
		bindingFromQtKeyEvent(event->nativeVirtualKey(), event->nativeScanCode(), displayName);
	if (!binding.isBound())
	{
		qWarning() << "Unsupported key event ignored";
		return;
	}

	m_binding = binding;
	qDebug() << "Key captured - Qt Key code:" << event->key() << "Native virtual key code"
			 << event->nativeVirtualKey() << "Native scan code" << event->nativeScanCode()
			 << "Key:" << displayName;

	updateDisplay();
	emit bindingChanged();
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
		emit bindingChanged();
	}

	// Always set focus when clicking on the field
	setFocus();
}

void ButtonInputBox::focusInEvent(QFocusEvent *event)
{
	QLineEdit::focusInEvent(event);
	emit focusReceived();
}
