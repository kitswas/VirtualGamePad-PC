#include "key_legends.hpp"

#include "input_keys.hpp"

#include <QChar>
#include <QString>

#ifdef WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__) && defined(HAVE_XKBCOMMON)
#include <xkbcommon/xkbcommon.h>
#endif

namespace
{
bool isKeypadUsage(quint16 usage)
{
	return usage >= 0x54 && usage <= 0x63;
}

#if defined(WIN32) || (defined(__linux__) && defined(HAVE_XKBCOMMON))
QString normalizeLegend(const QString &raw, const QString &fallback)
{
	const QString trimmed = raw.trimmed();
	if (trimmed.isEmpty() || trimmed.size() > 5)
		return fallback;
	if (trimmed == QStringLiteral("?") && fallback != trimmed)
		return fallback;
	for (const QChar ch : trimmed)
	{
		if (ch.category() == QChar::Other_Control)
			return fallback;
	}
	if (trimmed.size() == 1 && trimmed.at(0).isLetter())
		return QString(trimmed.at(0).toUpper());
	return trimmed;
}
#endif
} // namespace

namespace input_keys
{
struct LayoutLegends::State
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

LayoutLegends::LayoutLegends()
{
	reload();
}

void LayoutLegends::reload()
{
	m_state = std::make_unique<State>();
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

LayoutLegends::~LayoutLegends() = default;

QString LayoutLegends::legendForUsage(quint16 usage, const QString &fallback) const
{
	if (!m_state)
		return fallback;
	if (isKeypadUsage(usage))
		return fallback;

#ifdef WIN32
	const quint16 scan = input_keys::windowsScanForUsage(usage);
	if (scan == 0)
		return fallback;
	const HKL layout = GetKeyboardLayout(0);
	const UINT scanByte = scan & 0xFFu;
	const UINT vk = MapVirtualKeyExW(scanByte, MAPVK_VSC_TO_VK_EX, layout);
	if (vk == 0)
		return fallback;
	BYTE keyState[256] = {};
	wchar_t buffer[64] = {};
	// Flag 0x4: do not change kernel keyboard/dead-key state.
	const int length = ToUnicodeEx(vk, scanByte, keyState, buffer, 64, 0x4, layout);
	if (length == 0)
		return fallback;
	const int charCount = length < 0 ? -length : length;
	if (charCount > 64)
		return fallback;
	return normalizeLegend(QString::fromUtf16(reinterpret_cast<const char16_t *>(buffer), charCount),
						   fallback);
#elif defined(__linux__) && defined(HAVE_XKBCOMMON)
	if (!m_state->state)
		return fallback;
	const quint16 evdev = input_keys::linuxKeyForUsage(usage);
	if (evdev == 0)
		return fallback;
	const xkb_keycode_t keycode = static_cast<xkb_keycode_t>(evdev) + 8u;
	const xkb_keysym_t sym = xkb_state_key_get_one_sym(m_state->state, keycode);
	if (sym == XKB_KEY_NoSymbol)
		return fallback;
	char buffer[64] = {};
	const int length = xkb_keysym_to_utf8(sym, buffer, sizeof(buffer));
	if (length <= 1)
		return fallback;
	return normalizeLegend(QString::fromUtf8(buffer, length - 1), fallback);
#else
	Q_UNUSED(usage);
	return fallback;
#endif
}
} // namespace input_keys
