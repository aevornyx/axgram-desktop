// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#pragma once

#include "ax/ui/settings/settings_ax_utils.h"
#include "ax/ax_settings.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"

namespace Settings::AxBuilder {

class AxSectionBuilder {
public:
	explicit AxSectionBuilder(Builder::SectionBuilder &builder);

	[[nodiscard]] Builder::SectionBuilder &base();

	struct SettingToggleArgs {
		QString id;
		QStringList altIds;
		rpl::producer<QString> title;
		BoolGetter getter = nullptr;
		BoolSetter setter = nullptr;
		IconDescriptor icon;
		QStringList keywords;
		rpl::producer<bool> shown;
	};
	Ui::SettingsButton *addSettingToggle(SettingToggleArgs &&args);

	struct ToggleArgs {
		QString id;
		QStringList altIds;
		rpl::producer<QString> title;
		Fn<bool()> getter;
		Fn<void(bool)> setter;
		IconDescriptor icon;
		QStringList keywords;
		rpl::producer<bool> shown;
	};
	Ui::SettingsButton *addToggle(ToggleArgs &&args);

	struct CollapsibleToggleArgs {
		QString id;
		QStringList altIds;
		rpl::producer<QString> title;
		std::vector<NestedEntry> checkboxes;
		bool toggledWhenAll = true;
		QStringList keywords;
	};
	Fn<void()> addCollapsibleToggle(CollapsibleToggleArgs &&args);

	struct ChooseButtonArgs {
		QString id;
		QStringList altIds;
		rpl::producer<QString> title;
		rpl::producer<QString> boxTitle;
		int initialSelection = 0;
		std::vector<QString> options;
		Fn<void(int)> setter;
		IconDescriptor icon;
		QStringList keywords;
	};
	void addChooseButton(ChooseButtonArgs &&args);

	struct SliderArgs {
		QString id;
		QStringList altIds;
		rpl::producer<QString> title;
		bool showTitle = true;
		int steps = 0;
		int current = 0;
		Fn<int(int)> indexToValue;
		Fn<void(int)> onChanged;
		Fn<void(int)> onFinalChanged;
		Fn<QString(int)> formatLabel;
		QStringList keywords;
	};
	void addSlider(SliderArgs &&args);

	void addBetaBadge(not_null<Ui::SettingsButton*> button);

	void addSectionDivider();

private:
	Builder::SectionBuilder &_builder;

};

} // namespace Settings::AxBuilder
