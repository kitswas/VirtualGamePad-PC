#pragma once

#include <QString>
#include <QtGlobal>
#include <memory>

namespace input_keys
{
// Resolves keyboard key legends from the active OS keyboard layout.
// The layout is captured when the instance is constructed; create a fresh
// instance (for example, when reopening Preferences) to pick up layout changes.
class LayoutLegends
{
  public:
	LayoutLegends();
	~LayoutLegends();
	LayoutLegends(const LayoutLegends &) = delete;
	LayoutLegends &operator=(const LayoutLegends &) = delete;
	LayoutLegends(LayoutLegends &&) = delete;
	LayoutLegends &operator=(LayoutLegends &&) = delete;

	QString legendForUsage(quint16 usage, const QString &fallback) const;
	void reload();

  private:
	struct State;
	std::unique_ptr<State> m_state;
};
} // namespace input_keys
