#pragma once

#include <QToolButton>

/**
 * @brief Visible "?" help button that shows its tooltip on hover or click.
 *
 * Interactive controls keep native hover tooltips; passive explanations use this
 * visible affordance so users can discover help without hovering first.
 */
class HelpHint final : public QToolButton
{
	Q_OBJECT

  public:
	explicit HelpHint(QWidget *parent = nullptr);

	void setHelpText(const QString &text);

  protected:
	void mouseReleaseEvent(QMouseEvent *event) override;
};
