#include "key_labels.hpp"

#include "input_keys.hpp"

#include <QChar>

#if defined(__linux__) && defined(HAVE_XKBCOMMON)
#include <xkbcommon/xkbcommon.h>
#endif

namespace
{
const input_keys::HidKeyRow *rowForUsage(quint16 usage)
{
	for (const auto &row : input_keys::kHidKeys)
	{
		if (row.usage == usage)
			return &row;
	}
	return nullptr;
}

#if defined(WIN32) || (defined(__linux__) && defined(HAVE_XKBCOMMON))
#ifdef WIN32
bool isCharacterUsage(quint16 usage)
{
	return (usage >= 0x04 && usage <= 0x27) || (usage >= 0x2D && usage <= 0x38) || usage == 0x64;
}
#endif

QString normalizeLayoutLabel(const QString &raw)
{
	const QString trimmed = raw.trimmed();
	if (trimmed.isEmpty() || trimmed.size() > 4)
		return {};
	if (trimmed == QStringLiteral("?"))
		return {};
	for (const QChar ch : trimmed)
	{
		if (ch.category() == QChar::Other_Control)
			return {};
	}
	if (trimmed.size() == 1 && trimmed.at(0).isLetter())
		return QString(trimmed.at(0).toUpper());
	return trimmed;
}
#endif

#ifdef WIN32
QString windowsKeyName(quint16 winScan)
{
	LONG lParam = static_cast<LONG>(winScan & 0xFFu) << 16;
	if ((winScan & 0xE000u) != 0)
		lParam |= 0x01000000L;
	wchar_t buffer[64] = {};
	const int length = GetKeyNameTextW(lParam, buffer, 64);
	if (length <= 0)
		return {};
	const QString name = QString::fromWCharArray(buffer, length).trimmed();
	if (name.isEmpty() || name.size() > 24 || name == QStringLiteral("?"))
		return {};
	for (const QChar ch : name)
	{
		if (ch.category() == QChar::Other_Control)
			return {};
	}
	return name;
}
#endif
} // namespace

namespace input_keys
{
struct KeyLabels::State
{
#if defined(__linux__) && defined(HAVE_XKBCOMMON)
	xkb_context *context = nullptr;
	xkb_keymap *keymap = nullptr;
	xkb_state *state = nullptr;

	~State()
	{
		if (state)
			xkb_state_unref(state);
		if (keymap)
			xkb_keymap_unref(keymap);
		if (context)
			xkb_context_unref(context);
	}
#endif
};

KeyLabels::KeyLabels() : m_state(std::make_unique<State>())
{
#if defined(__linux__) && defined(HAVE_XKBCOMMON)
	m_state->context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	if (!m_state->context)
		return;
	m_state->keymap = xkb_keymap_new_from_names(m_state->context, nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS);
	if (!m_state->keymap)
		return;
	m_state->state = xkb_state_new(m_state->keymap);
#endif
}

KeyLabels::~KeyLabels() = default;

QString KeyLabels::labelFor(const InputBinding &binding) const
{
	if (binding.kind == InputKind::Key)
		return labelForUsage(binding.keyUsage);
	if (binding.kind == InputKind::MouseButton)
	{
		switch (binding.mouseButton)
		{
		case MouseButton::Left:
			return QStringLiteral("Left Click");
		case MouseButton::Right:
			return QStringLiteral("Right Click");
		case MouseButton::Middle:
			return QStringLiteral("Middle Click");
		default:
			break;
		}
	}
	return {};
}

QString KeyLabels::labelForUsage(quint16 usage) const
{
	const HidKeyRow *row = rowForUsage(usage);
	if (!row)
		return {};
	const QString fallback = QString::fromUtf8(row->fallbackLabel);

#ifdef WIN32
	if (isCharacterUsage(usage))
	{
		const HKL layout = GetKeyboardLayout(0);
		const UINT scan = row->winScan & 0xFFu;
		const UINT vk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, layout);
		if (vk != 0)
		{
			BYTE keyState[256] = {};
			wchar_t buffer[16] = {};
			// Flag 0x4 reads the active layout without changing dead-key state.
			const int length = ToUnicodeEx(vk, scan, keyState, buffer, 16, 0x4, layout);
			if (length != 0)
			{
				const int count = length < 0 ? -length : length;
				if (count > 0 && count <= 16)
				{
					const QString label = normalizeLayoutLabel(
						QString::fromUtf16(reinterpret_cast<const char16_t *>(buffer), count));
					if (!label.isEmpty())
						return label;
				}
			}
		}
	}
	const QString name = windowsKeyName(row->winScan);
	return name.isEmpty() ? fallback : name;
#elif defined(__linux__) && defined(HAVE_XKBCOMMON)
	if (!m_state || !m_state->state)
		return fallback;
	const xkb_keycode_t keycode = static_cast<xkb_keycode_t>(row->linuxKey) + 8u;
	const xkb_keysym_t sym = xkb_state_key_get_one_sym(m_state->state, keycode);
	if (sym != XKB_KEY_NoSymbol)
	{
		char buffer[64] = {};
		const int length = xkb_keysym_to_utf8(sym, buffer, sizeof(buffer));
		if (length > 1)
		{
			const QString label = normalizeLayoutLabel(QString::fromUtf8(buffer, length - 1));
			if (!label.isEmpty())
				return label;
		}
	}
	return fallback;
#else
	return fallback;
#endif
}

QString builtInLabel(const InputBinding &binding)
{
	if (binding.kind == InputKind::Key)
	{
		const HidKeyRow *row = rowForUsage(binding.keyUsage);
		return row ? QString::fromUtf8(row->fallbackLabel) : QString();
	}
	if (binding.kind == InputKind::MouseButton)
	{
		switch (binding.mouseButton)
		{
		case MouseButton::Left:
			return QStringLiteral("Left Click");
		case MouseButton::Right:
			return QStringLiteral("Right Click");
		case MouseButton::Middle:
			return QStringLiteral("Middle Click");
		default:
			break;
		}
	}
	return {};
}
} // namespace input_keys
