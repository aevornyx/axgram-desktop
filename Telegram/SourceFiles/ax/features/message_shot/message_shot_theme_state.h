// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#pragma once

#include "data/data_cloud_themes.h"
#include "ui/chat/chat_theme.h"
#include "ui/style/style_core_palette.h"
#include "window/themes/window_theme.h"
#include "window/themes/window_themes_embedded.h"
#include "window/window_session_controller.h"

#include <memory>
#include <optional>

namespace AxFeatures::MessageShot {

enum class SavedThemeApplyResult {
	AppliedSync,
	AwaitingAsync,
	Failed,
};

void setDefaultSelected(Window::Theme::EmbeddedType type);
Window::Theme::EmbeddedType getSelectedFromDefault();

void setDefaultSelectedColor(QColor color);
std::optional<QColor> getSelectedColorFromDefault();

void setCustomSelected(Data::CloudTheme theme);
std::optional<Data::CloudTheme> getSelectedFromCustom();

void resetDefaultSelected();
void resetCustomSelected();

rpl::producer<> resetDefaultSelectedEvents();
rpl::producer<> resetCustomSelectedEvents();

void setTheme(Data::CloudTheme theme);
rpl::producer<Data::CloudTheme> themeChosen();

void setPalette(const style::palette &palette);
rpl::producer<style::palette> paletteChosen();

[[nodiscard]] std::optional<Ui::ChatThemeBackground> themeBackground(
	const Window::Theme::Instance &instance);
[[nodiscard]] Ui::ChatThemeBackground defaultThemeBackground();
void setChosenBackground(std::optional<Ui::ChatThemeBackground> background);
void setPersistedBackground(
	std::optional<Ui::ChatThemeBackground> background);
void persistChosenBackground();
std::optional<Ui::ChatThemeBackground> getPersistedBackground();

void ensureChatThemesRefreshed();
QString resolveThemeName();
QString embeddedThemeDisplayName(Window::Theme::EmbeddedType type);
std::shared_ptr<style::palette> getPersistedPalette();
void setPersistedPalette(std::shared_ptr<style::palette> palette);
SavedThemeApplyResult applySavedThemePalette(
	std::shared_ptr<style::palette> palette,
	Fn<void()> onApplied);
void subscribeToCloudThemeLoad(
	not_null<Window::SessionController*> controller,
	std::shared_ptr<style::palette> palette,
	Fn<void()> onApplied);

} // namespace AxFeatures::MessageShot
