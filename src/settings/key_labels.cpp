#include "key_labels.hpp"

#include "input_keys.hpp"

#include <QChar>
#include <array>

#if defined(__linux__) && defined(HAVE_XKBCOMMON)
#include <xkbcommon/xkbcommon.h>
#endif

namespace
{
QString mouseButtonLabel(MouseButton button)
{
	const MouseButtonInfo *info = mouseButtonInfo(button);
	return info ? QString::fromUtf8(info->label) : QString();
}

#if defined(WIN32) || (defined(__linux__) && defined(HAVE_XKBCOMMON))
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
inline constexpr int kKeyNameBufferSize = 64;
inline constexpr int kKeyNameMaxLength = 24;
inline constexpr int kUnicodeBufferSize = 16;
inline constexpr std::size_t kKeyStateSize = 256;
inline constexpr int kScanCodeShift = 16;
inline constexpr LONG kExtendedKeyFlag = 0x01000000L;
// ToUnicodeEx flag 0x4 reads the active layout without changing dead-key state.
inline constexpr UINT kToUnicodeReadWithoutStateChange = 0x4;

QString windowsKeyName(quint16 winScan)
{
	LONG lParam = static_cast<LONG>(winScan & 0xFFu) << kScanCodeShift;
	if ((winScan & 0xE000u) != 0)
		lParam |= kExtendedKeyFlag;
	std::array<wchar_t, kKeyNameBufferSize> buffer{};
	const int length = GetKeyNameTextW(lParam, buffer.data(), kKeyNameBufferSize);
	if (length <= 0)
		return {};
	const QString name = QString::fromWCharArray(buffer.data(), length).trimmed();
	if (name.isEmpty() || name.size() > kKeyNameMaxLength || name == QStringLiteral("?"))
		return {};
	for (const QChar ch : name)
	{
		if (ch.category() == QChar::Other_Control)
			return {};
	}
	return name;
}

QString windowsCharacterLabel(const input_keys::HidKeyRow &row)
{
	const HKL layout = GetKeyboardLayout(0);
	const UINT scan = row.winScan;
	const UINT vk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, layout);
	if (vk == 0)
		return {};
	std::array<BYTE, kKeyStateSize> keyState{};
	std::array<wchar_t, kUnicodeBufferSize> buffer{};
	const int length = ToUnicodeEx(vk,
								   scan,
								   keyState.data(),
								   buffer.data(),
								   kUnicodeBufferSize,
								   kToUnicodeReadWithoutStateChange,
								   layout);
	if (length == 0)
		return {};
	// Dead keys return a negative length; count covers the code units produced.
	const int count = length < 0 ? -length : length;
	if (count <= 0 || count > kUnicodeBufferSize)
		return {};
	return normalizeLayoutLabel(QString::fromWCharArray(buffer.data(), count));
}
#endif

#if defined(__linux__) && defined(HAVE_XKBCOMMON)
inline constexpr int kXkbUtf8BufferSize = 64;

QString linuxXkbLabel(xkb_state *state, const input_keys::HidKeyRow &row)
{
	if (!state)
		return {};
	const xkb_keycode_t keycode = static_cast<xkb_keycode_t>(row.linuxKey) + input_keys::kX11ScanCodeOffset;
	const xkb_keysym_t sym = xkb_state_key_get_one_sym(state, keycode);
	if (sym == XKB_KEY_NoSymbol)
		return {};
	std::array<char, kXkbUtf8BufferSize> buffer{};
	const int length = xkb_keysym_to_utf8(sym, buffer.data(), buffer.size());
	if (length <= 1)
		return {};
	// xkb_keysym_to_utf8 returns a NUL-terminated string, so length includes the NUL.
	return normalizeLayoutLabel(QString::fromUtf8(buffer.data(), length - 1));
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
		return mouseButtonLabel(binding.mouseButton);
	return {};
}

QString KeyLabels::labelForUsage(quint16 usage) const
{
	const HidKeyRow *row = rowForUsage(usage);
	if (!row)
		return {};
	const QString fallback = QString::fromUtf8(row->fallbackLabel);

#ifdef WIN32
	if (row->isCharacter)
	{
		const QString label = windowsCharacterLabel(*row);
		if (!label.isEmpty())
			return label;
	}
	const QString name = windowsKeyName(windowsScanCode(*row));
	return name.isEmpty() ? fallback : name;
#elif defined(__linux__) && defined(HAVE_XKBCOMMON)
	if (!m_state || !m_state->state)
		return fallback;
	const QString label = linuxXkbLabel(m_state->state, *row);
	return label.isEmpty() ? fallback : label;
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
		return mouseButtonLabel(binding.mouseButton);
	return {};
}
} // namespace input_keys
