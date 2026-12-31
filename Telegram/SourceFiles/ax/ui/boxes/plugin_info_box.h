// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#pragma once

#include "ax/utils/metadata_parsers.h"

namespace Window {
class SessionController;
} // namespace Window

namespace Ui {

class GenericBox;

void ShowPluginInfoBox(
	not_null<Window::SessionController*> controller,
	const QString &pluginPath,
	AxMetadata::PluginMetadata metadata);

} // namespace Ui
