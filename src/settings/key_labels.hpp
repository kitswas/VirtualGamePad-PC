#pragma once

#include "input_types.hpp"

#include <QString>
#include <memory>

namespace input_keys
{
/**
 * @brief Resolves user-facing key labels for the active OS keyboard layout.
 *
 * Labels are never stored in profiles: they are derived from the portable
 * HID usage / mouse button each time the UI needs to display a binding.
 */
class KeyLabels
{
  public:
	KeyLabels();
	~KeyLabels();
	KeyLabels(const KeyLabels &) = delete;
	KeyLabels &operator=(const KeyLabels &) = delete;
	KeyLabels(KeyLabels &&) = delete;
	KeyLabels &operator=(KeyLabels &&) = delete;

	QString labelFor(const InputBinding &binding) const;
	QString labelForUsage(quint16 usage) const;

  private:
	struct State;
	std::unique_ptr<State> m_state;
};

/// @brief Layout-independent label used when OS lookup is unavailable.
QString builtInLabel(const InputBinding &binding);
} // namespace input_keys
