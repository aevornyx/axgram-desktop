// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#include "ax/ax_settings.h"
#include "ax/data/media_storage.h"

#include "ax/features/filters/filters_cache_controller.h"
#include "ax/features/streamer_mode/streamer_mode.h"
#include "ax/features/translator/ax_translator.h"
#include "ax/ui/ax_logo.h"
#include "ax/ax_ui_settings.h"
#include "ax/ax_worker.h"
#include "ax/ui/ax_logo.h"
#include "ax/features/streamer_mode/streamer_mode.h"
#include "core/application.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "platform/platform_translate_provider.h"
#include "rpl/combine.h"
#include "window/window_controller.h"
#include "lang_auto.h"
#include "tray.h"

#include <fstream>
#include <QApplication>
#include <QFile>
#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <QtWidgets/QApplication>

using json = nlohmann::json;

namespace {

QString settingsFile() {
	return cWorkingDir() + u"tdata/ax_settings.json"_q;
}

[[nodiscard]] QString SettingsPath() {
	// AxGram: настройки лежали в ayu_settings.json по исходному проекту.
	// Переносим файл один раз, иначе пользователь получил бы настройки
	// по умолчанию и решил, что всё сбросилось.
	const auto path = settingsFile();
	if (!QFile::exists(path)) {
		const auto legacy = cWorkingDir() + u"tdata/ayu_settings.json"_q;
		if (QFile::exists(legacy)) {
			QFile::rename(legacy, path);
		}
	}
	return path;
}

void RepaintApp() {
	for (const auto widget : QApplication::allWidgets()) {
		widget->update();
	}
}

template <typename Type>
[[nodiscard]] Type ValueOr(
		const json &j,
		const char *key,
		const Type &fallback) {
	const auto i = j.find(key);
	if (i == j.end()) {
		return fallback;
	}
	try {
		return i->get<Type>();
	} catch (...) {
		return fallback;
	}
}

[[nodiscard]] json ReadSettingsJson() {
	auto file = QFile(SettingsPath());
	if (!file.open(QIODevice::ReadOnly)) {
		return json();
	}
	const auto bytes = file.readAll();
	auto result = json::parse(bytes.cbegin(), bytes.cend(), nullptr, false);
	if (!result.is_object()) {
		LOG(("AxGramSettings: failed to read settings file (not json-like)"));
		return json();
	}
	return result;
}

rpl::lifetime lifetime; // idk reactivity dies when placed in `GhostModeAccountSettings` as field

} // namespace

GhostModeAccountSettings::GhostModeAccountSettings() {
	rpl::combine(
		_sendReadMessages.value(),
		_sendReadMessagesLocked.value(),
		_sendReadStories.value(),
		_sendReadStoriesLocked.value(),
		_sendOnlinePackets.value(),
		_sendOnlinePacketsLocked.value(),
		_sendUploadProgress.value(),
		_sendUploadProgressLocked.value(),
		_sendOfflinePacketAfterOnline.value(),
		_sendOfflinePacketAfterOnlineLocked.value()
	) | rpl::on_next([=](
			bool readMsg,
			bool readMsgLocked,
			bool readStories,
			bool readStoriesLocked,
			bool online,
			bool onlineLocked,
			bool upload,
			bool uploadLocked,
			bool offline,
			bool offlineLocked) {
		_ghostModeActive = (readMsgLocked || !readMsg)
			&& (readStoriesLocked || !readStories)
			&& (onlineLocked || !online)
			&& (uploadLocked || !upload)
			&& (offlineLocked || offline);
	}, lifetime);
}

void GhostModeAccountSettings::setSendReadMessages(bool val) {
	if (_sendReadMessages.current() == val) return;
	_sendReadMessages = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendReadStories(bool val) {
	if (_sendReadStories.current() == val) return;
	_sendReadStories = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendOnlinePackets(bool val) {
	if (_sendOnlinePackets.current() == val) return;
	_sendOnlinePackets = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendUploadProgress(bool val) {
	if (_sendUploadProgress.current() == val) return;
	_sendUploadProgress = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendOfflinePacketAfterOnline(bool val) {
	if (_sendOfflinePacketAfterOnline.current() == val) return;
	_sendOfflinePacketAfterOnline = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setMarkReadAfterAction(bool val) {
	if (_markReadAfterAction.current() == val) return;
	_markReadAfterAction = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setUseScheduledMessages(bool val) {
	if (_useScheduledMessages.current() == val) return;
	_useScheduledMessages = val;
	AxSettings::save();
}

bool GhostModeAccountSettings::shouldSendWithoutSound() const {
	switch (_sendWithoutSound.current()) {
	case SendWithoutSoundOption::Never:
		return false;
	case SendWithoutSoundOption::InGhostMode:
		return isGhostModeActive();
	case SendWithoutSoundOption::Always:
		return true;
	}
	Unexpected("Value in GhostModeAccountSettings::shouldSendWithoutSound.");
}

void GhostModeAccountSettings::setSendWithoutSound(
		SendWithoutSoundOption val) {
	if (_sendWithoutSound.current() == val) return;
	_sendWithoutSound = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSuggestGhostModeBeforeViewingStory(bool val) {
	if (_suggestGhostModeBeforeViewingStory.current() == val) return;
	_suggestGhostModeBeforeViewingStory = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setGhostModeEnabled(bool val) {
	if (!_sendReadMessagesLocked.current()) _sendReadMessages = !val;
	if (!_sendReadStoriesLocked.current()) _sendReadStories = !val;
	if (!_sendOnlinePacketsLocked.current()) _sendOnlinePackets = !val;
	if (!_sendUploadProgressLocked.current()) _sendUploadProgress = !val;
	if (!_sendOfflinePacketAfterOnlineLocked.current()) _sendOfflinePacketAfterOnline = val;
	AxSettings::save();

	if (val) {
		if (const auto window = Core::App().activeWindow()) {
			if (const auto session = window->maybeSession()) {
				AxWorker::markAsOnline(session);
			}
		}
	}
}

void GhostModeAccountSettings::setSendReadMessagesLocked(bool val) {
	if (_sendReadMessagesLocked.current() == val) return;
	_sendReadMessagesLocked = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendReadStoriesLocked(bool val) {
	if (_sendReadStoriesLocked.current() == val) return;
	_sendReadStoriesLocked = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendOnlinePacketsLocked(bool val) {
	if (_sendOnlinePacketsLocked.current() == val) return;
	_sendOnlinePacketsLocked = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendUploadProgressLocked(bool val) {
	if (_sendUploadProgressLocked.current() == val) return;
	_sendUploadProgressLocked = val;
	AxSettings::save();
}

void GhostModeAccountSettings::setSendOfflinePacketAfterOnlineLocked(bool val) {
	if (_sendOfflinePacketAfterOnlineLocked.current() == val) return;
	_sendOfflinePacketAfterOnlineLocked = val;
	AxSettings::save();
}

void to_json(nlohmann::json &j, const GhostModeAccountSettings &s) {
	j = nlohmann::json{
		{"sendReadMessages", s._sendReadMessages.current()},
		{"sendReadStories", s._sendReadStories.current()},
		{"sendOnlinePackets", s._sendOnlinePackets.current()},
		{"sendUploadProgress", s._sendUploadProgress.current()},
		{"sendOfflinePacketAfterOnline", s._sendOfflinePacketAfterOnline.current()},
		{"markReadAfterAction", s._markReadAfterAction.current()},
		{"useScheduledMessages", s._useScheduledMessages.current()},
		{"sendWithoutSound", s._sendWithoutSound.current()},
		{"suggestGhostModeBeforeViewingStory", s._suggestGhostModeBeforeViewingStory.current()},
		{"sendReadMessagesLocked", s._sendReadMessagesLocked.current()},
		{"sendReadStoriesLocked", s._sendReadStoriesLocked.current()},
		{"sendOnlinePacketsLocked", s._sendOnlinePacketsLocked.current()},
		{"sendUploadProgressLocked", s._sendUploadProgressLocked.current()},
		{"sendOfflinePacketAfterOnlineLocked", s._sendOfflinePacketAfterOnlineLocked.current()}
	};
}

void from_json(const nlohmann::json &j, GhostModeAccountSettings &s) {
	s._sendReadMessages = ValueOr(j, "sendReadMessages", true);
	s._sendReadStories = ValueOr(j, "sendReadStories", true);
	s._sendOnlinePackets = ValueOr(j, "sendOnlinePackets", true);
	s._sendUploadProgress = ValueOr(j, "sendUploadProgress", true);
	s._sendOfflinePacketAfterOnline = ValueOr(j, "sendOfflinePacketAfterOnline", false);
	s._markReadAfterAction = ValueOr(j, "markReadAfterAction", true);
	s._useScheduledMessages = ValueOr(j, "useScheduledMessages", false);
	const auto sendWithoutSound = j.find("sendWithoutSound");
	s._sendWithoutSound = (sendWithoutSound == j.end())
		? SendWithoutSoundOption::Never
		: sendWithoutSound->is_boolean()
		? (sendWithoutSound->get<bool>()
			? SendWithoutSoundOption::Always
			: SendWithoutSoundOption::Never)
		: sendWithoutSound->get<SendWithoutSoundOption>();
	s._suggestGhostModeBeforeViewingStory = ValueOr(j, "suggestGhostModeBeforeViewingStory", true);
	s._sendReadMessagesLocked = ValueOr(j, "sendReadMessagesLocked", false);
	s._sendReadStoriesLocked = ValueOr(j, "sendReadStoriesLocked", false);
	s._sendOnlinePacketsLocked = ValueOr(j, "sendOnlinePacketsLocked", false);
	s._sendUploadProgressLocked = ValueOr(j, "sendUploadProgressLocked", false);
	s._sendOfflinePacketAfterOnlineLocked = ValueOr(j, "sendOfflinePacketAfterOnlineLocked", false);
}

void MessageShotSettings::setShowBackground(bool val) {
	if (_showBackground.current() == val) return;
	_showBackground = val;
	AxSettings::save();
}

void MessageShotSettings::setShowDate(bool val) {
	if (_showDate.current() == val) return;
	_showDate = val;
	AxSettings::save();
}

void MessageShotSettings::setShowReactions(bool val) {
	if (_showReactions.current() == val) return;
	_showReactions = val;
	AxSettings::save();
}

void MessageShotSettings::setShowHeaderDecorations(bool val) {
	if (_showHeaderDecorations.current() == val) return;
	_showHeaderDecorations = val;
	AxSettings::save();
}

void MessageShotSettings::setShowColorfulReplies(bool val) {
	if (_showColorfulReplies.current() == val) return;
	_showColorfulReplies = val;
	AxSettings::save();
}

void MessageShotSettings::setRevealSpoilers(bool val) {
	if (_revealSpoilers.current() == val) return;
	_revealSpoilers = val;
	AxSettings::save();
}

bool MessageShotSettings::isCloudThemeEmpty() const {
	return !_cloudThemeId.current()
		&& !_cloudThemeAccessHash.current()
		&& !_cloudThemeDocumentId.current()
		&& _cloudThemeTitle.current().isEmpty();
}

void MessageShotSettings::clearCloudThemeData() {
	_cloudThemeId = uint64(0);
	_cloudThemeAccessHash = uint64(0);
	_cloudThemeDocumentId = uint64(0);
	_cloudThemeTitle = QString();
	_cloudThemeAccountId = uint64(0);
}

void MessageShotSettings::setEmbeddedTheme(int type, uint32 accentColor) {
	if (_embeddedThemeType.current() == type
		&& _embeddedThemeAccentColor.current() == accentColor
		&& isCloudThemeEmpty()) {
		return;
	}
	_embeddedThemeType = type;
	_embeddedThemeAccentColor = accentColor;
	clearCloudThemeData();
	AxSettings::save();
}

void MessageShotSettings::setCloudTheme(
		uint64 accountId,
		uint64 id,
		uint64 accessHash,
		uint64 documentId,
		const QString &title) {
	if (_embeddedThemeType.current() == -1
		&& _embeddedThemeAccentColor.current() == 0
		&& _cloudThemeAccountId.current() == accountId
		&& _cloudThemeId.current() == id
		&& _cloudThemeAccessHash.current() == accessHash
		&& _cloudThemeDocumentId.current() == documentId
		&& _cloudThemeTitle.current() == title) {
		return;
	}
	_embeddedThemeType = -1;
	_embeddedThemeAccentColor = uint32(0);
	_cloudThemeAccountId = accountId;
	_cloudThemeId = id;
	_cloudThemeAccessHash = accessHash;
	_cloudThemeDocumentId = documentId;
	_cloudThemeTitle = title;
	AxSettings::save();
}

void MessageShotSettings::clearTheme() {
	if (_embeddedThemeType.current() == -1
		&& _embeddedThemeAccentColor.current() == 0
		&& isCloudThemeEmpty()) {
		return;
	}
	_embeddedThemeType = -1;
	_embeddedThemeAccentColor = uint32(0);
	clearCloudThemeData();
	AxSettings::save();
}

void to_json(nlohmann::json &j, const MessageShotSettings &s) {
	j = nlohmann::json{
		{"showBackground", s._showBackground.current()},
		{"showDate", s._showDate.current()},
		{"showReactions", s._showReactions.current()},
		{"showHeaderDecorations", s._showHeaderDecorations.current()},
		{"showColorfulReplies", s._showColorfulReplies.current()},
		{"revealSpoilers", s._revealSpoilers.current()},
		{"embeddedThemeType", s._embeddedThemeType.current()},
		{"embeddedThemeAccentColor", s._embeddedThemeAccentColor.current()},
		{"cloudThemeId", s._cloudThemeId.current()},
		{"cloudThemeAccessHash", s._cloudThemeAccessHash.current()},
		{"cloudThemeDocumentId", s._cloudThemeDocumentId.current()},
		{"cloudThemeTitle", s._cloudThemeTitle.current()},
		{"cloudThemeAccountId", s._cloudThemeAccountId.current()},
	};
}

void from_json(const nlohmann::json &j, MessageShotSettings &s) {
	s._showBackground = ValueOr(j, "showBackground", true);
	s._showDate = ValueOr(j, "showDate", false);
	s._showReactions = ValueOr(j, "showReactions", false);
	s._showHeaderDecorations = ValueOr(j, "showHeaderDecorations", true);
	s._showColorfulReplies = ValueOr(j, "showColorfulReplies", true);
	s._revealSpoilers = ValueOr(j, "revealSpoilers", true);
	s._embeddedThemeType = ValueOr(j, "embeddedThemeType", ValueOr(j, "themeType", -1));
	s._embeddedThemeAccentColor = ValueOr(j, "embeddedThemeAccentColor", ValueOr(j, "themeAccentColor", uint32(0)));
	s._cloudThemeId = ValueOr(j, "cloudThemeId", uint64(0));
	s._cloudThemeAccessHash = ValueOr(j, "cloudThemeAccessHash", uint64(0));
	s._cloudThemeDocumentId = ValueOr(j, "cloudThemeDocumentId", uint64(0));
	s._cloudThemeTitle = ValueOr(j, "cloudThemeTitle", QString());
	s._cloudThemeAccountId = ValueOr(j, "cloudThemeAccountId", uint64(0));
}

AxSettings::AxSettings()
: _appIcon(AxAssets::DEFAULT_ICON)
, _editedMark(Core::IsAppLaunched()
	? tr::lng_edited(tr::now)
	: u"edited"_q) {
}

AxSettings &AxSettings::getInstance() {
	static AxSettings instance;
	return instance;
}

void AxSettings::load() {
	auto &settings = getInstance();

	auto p = ReadSettingsJson();
	if (p.is_object()) {
		if (!p.contains("ghostModeSettings")) {
			p["ghostModeSettings"] = nlohmann::json::object({
				{"0", {
					{"sendReadMessages", ValueOr(p, "sendReadMessages", true)},
					{"sendReadStories", ValueOr(p, "sendReadStories", true)},
					{"sendOnlinePackets", ValueOr(p, "sendOnlinePackets", true)},
					{"sendUploadProgress", ValueOr(p, "sendUploadProgress", true)},
					{"sendOfflinePacketAfterOnline", ValueOr(p, "sendOfflinePacketAfterOnline", false)},
					{"markReadAfterAction", ValueOr(p, "markReadAfterAction", true)},
					{"useScheduledMessages", ValueOr(p, "useScheduledMessages", false)},
					{"sendWithoutSound", ValueOr(p, "sendWithoutSound", false)}
				}}
			});
			p["useGlobalGhostMode"] = true;

			LOG(("AxGramSettings: migrated ghost mode settings to per-account format"));
		}

		try {
			from_json(p, settings);
		} catch (...) {
			LOG(("AxGramSettings: failed to parse settings file"));
		}
	}

	if (cGhost()) {
		auto &ghost = AxSettings::ghost();
		ghost._sendReadMessages = false;
		ghost._sendReadStories = false;
		ghost._sendOnlinePackets = false;
		ghost._sendUploadProgress = false;
		ghost._sendOfflinePacketAfterOnline = true;
	}

	settings.validate();
}

void AxSettings::save() {
	const auto data = json(getInstance()).dump(
		4,
		' ',
		false,
		json::error_handler_t::replace);

	auto file = QSaveFile(SettingsPath());
	if (!file.open(QIODevice::WriteOnly)) {
		LOG(("AxGramSettings: failed to open settings file for writing"));
		return;
	}
	file.write(data.data(), qint64(data.size()));
	if (!file.commit()) {
		LOG(("AxGramSettings: failed to write settings file"));
	}
}

void AxSettings::reset() {
	auto &settings = getInstance();
	auto ghostAccounts = base::take(settings._ghostAccounts);
	settings = AxSettings();
	for (const auto &[userId, account] : ghostAccounts) {
		from_json(json::object(), *account);
	}
	settings._ghostAccounts = std::move(ghostAccounts);
	save();
}

GhostModeAccountSettings &AxSettings::ghost(not_null<Main::Session*> session) {
	return ghost(session->userId().bare);
}

GhostModeAccountSettings &AxSettings::ghost(uint64 userId) {
	auto &settings = getInstance();
	const auto overriddenId = settings.getOverriddenGhostUserId(userId);

	auto it = settings._ghostAccounts.find(overriddenId);
	if (it == settings._ghostAccounts.end()) {
		auto account = std::make_unique<GhostModeAccountSettings>();
		it = settings._ghostAccounts.emplace(overriddenId, std::move(account)).first;
	}

	return *it->second;
}

GhostModeAccountSettings &AxSettings::ghost() {
	if (const auto window = Core::App().activeWindow()) {
		if (const auto session = window->maybeSession()) {
			return ghost(session);
		}
	}
	return ghost(0);
}

void AxSettings::setUseGlobalGhostMode(bool val) {
	if (_useGlobalGhostMode.current() == val) return;
	_useGlobalGhostMode = val;
	save();
}

void AxSettings::addShadowBan(int64 id) {
	if (_shadowBanIds.insert(id).second) {
		FiltersCacheController::rebuildCache();
		FiltersCacheController::fireUpdate();
		save();
	}
}

void AxSettings::removeShadowBan(int64 id) {
	if (_shadowBanIds.erase(id) > 0) {
		FiltersCacheController::rebuildCache();
		FiltersCacheController::fireUpdate();
		save();
	}
}

void AxSettings::validate() {
	AxSettings defaults;
	auto modified = false;

	const auto validateRange = [&](auto &var, auto min, auto max, const auto &defaultVar) {
		if (var.current() < min || var.current() > max) {
			var = defaultVar.current();
			modified = true;
		}
	};

	const auto validateEnum = [&](auto &var, const auto &defaultVar, int max = 2) {
		const auto intVal = static_cast<int>(var.current());
		if (intVal < 0 || intVal > max) {
			var = defaultVar.current();
			modified = true;
		}
	};

	validateEnum(_showPeerId, defaults._showPeerId);
	validateEnum(_channelBottomButton, defaults._channelBottomButton, 3);
	validateEnum(_showReactionsPanelInContextMenu, defaults._showReactionsPanelInContextMenu);
	validateEnum(_showViewsPanelInContextMenu, defaults._showViewsPanelInContextMenu);
	validateEnum(_showHideMessageInContextMenu, defaults._showHideMessageInContextMenu);
	validateEnum(_showUserMessagesInContextMenu, defaults._showUserMessagesInContextMenu);
	validateEnum(_showMessageDetailsInContextMenu, defaults._showMessageDetailsInContextMenu);
	validateEnum(_showRepeatMessageInContextMenu, defaults._showRepeatMessageInContextMenu);
	validateEnum(_showAddFilterInContextMenu, defaults._showAddFilterInContextMenu);

	validateEnum(_translationProvider, defaults._translationProvider, 4);
	if ((_translationProvider.current() == TranslationProvider::Native)
		&& !Platform::IsTranslateProviderAvailable()) {
		_translationProvider = defaults._translationProvider.current();
		modified = true;
	}

	validateRange(_messageBubbleRadius, 0, 16, defaults._messageBubbleRadius);
	validateRange(_wideMultiplier, 0.5, 4.0, defaults._wideMultiplier);
	validateRange(_avatarCorners, 0, AxUiSettings::kMaxAvatarCorners, defaults._avatarCorners);

	const auto embeddedType = _messageShotSettings._embeddedThemeType.current();
	const auto embeddedTypeValid = (embeddedType == -1) || (embeddedType >= 0 && embeddedType <= 3); // from Window::Theme::EmbeddedType::DayBlue to Window::Theme::EmbeddedType::NightGreen
	if (!embeddedTypeValid) {
		_messageShotSettings._embeddedThemeType = defaults._messageShotSettings._embeddedThemeType.current();
		_messageShotSettings._embeddedThemeAccentColor = defaults._messageShotSettings._embeddedThemeAccentColor.current();
		modified = true;
	}

	if (modified) {
		save();
	}
}

void AxSettings::setArchiveMediaLimitMb(int value) {
	if (value != -1 && value != 0 && value != 512 && value != 2048 && value != 5120 && value != 10240) value = 5120;
	AxMedia::SetLimitMb(value);
	if (_archiveMediaLimitMb.current() == value) return;
	_archiveMediaLimitMb = value;
	save();
}

void AxSettings::setSaveDeletedMessages(bool val) {
	if (_saveDeletedMessages.current() == val) return;
	_saveDeletedMessages = val;
	save();
}

void AxSettings::setSaveMessagesHistory(bool val) {
	if (_saveMessagesHistory.current() == val) return;
	_saveMessagesHistory = val;
	save();
}

void AxSettings::setSaveForBots(bool val) {
	if (_saveForBots.current() == val) return;
	_saveForBots = val;
	save();
}

void AxSettings::setFiltersEnabled(bool val) {
	if (_filtersEnabled.current() == val) return;
	_filtersEnabled = val;
	save();
}

void AxSettings::setFiltersEnabledInChats(bool val) {
	if (_filtersEnabledInChats.current() == val) return;
	_filtersEnabledInChats = val;
	save();
}

void AxSettings::setHideFromBlocked(bool val) {
	if (_hideFromBlocked.current() == val) return;
	_hideFromBlocked = val;
	save();
}

void AxSettings::setSemiTransparentDeletedMessages(bool val) {
	if (_semiTransparentDeletedMessages.current() == val) return;
	_semiTransparentDeletedMessages = val;
	save();
}

void AxSettings::setDisableAds(bool val) {
	if (_disableAds.current() == val) return;
	_disableAds = val;
	save();
}

void AxSettings::setDisableStories(bool val) {
	if (_disableStories.current() == val) return;
	_disableStories = val;
	save();
}

void AxSettings::setDisableCustomBackgrounds(bool val) {
	if (_disableCustomBackgrounds.current() == val) return;
	_disableCustomBackgrounds = val;
	save();
}

void AxSettings::setHidePremiumStatuses(bool val) {
	if (_hidePremiumStatuses.current() == val) return;
	_hidePremiumStatuses = val;
	save();
}

void AxSettings::setShowOnlyAddedEmojisAndStickers(bool val) {
	if (_showOnlyAddedEmojisAndStickers.current() == val) return;
	_showOnlyAddedEmojisAndStickers = val;
	save();
}

void AxSettings::setCollapseSimilarChannels(bool val) {
	if (_collapseSimilarChannels.current() == val) return;
	_collapseSimilarChannels = val;
	save();
}

void AxSettings::setHideSimilarChannels(bool val) {
	if (_hideSimilarChannels.current() == val) return;
	_hideSimilarChannels = val;
	save();
}

void AxSettings::setMessageBubbleRadius(int val) {
	if (_messageBubbleRadius.current() == val) return;
	_messageBubbleRadius = val;
	save();
}

void AxSettings::setWideMultiplier(double val) {
	if (_wideMultiplier.current() == val) return;
	_wideMultiplier = val;
	// doesn't work because it should be set before style::StartManager()
	// AxUiSettings::setWideMultiplier(val);
	// repaintApp();
	save();
}

void AxSettings::setSpoofWebviewAsAndroid(bool val) {
	if (_spoofWebviewAsAndroid.current() == val) return;
	_spoofWebviewAsAndroid = val;
	save();
}

void AxSettings::setDisableOpenLinkWarning(bool val) {
	if (_disableOpenLinkWarning.current() == val) return;
	_disableOpenLinkWarning = val;
	save();
}

void AxSettings::setIncreaseWebviewHeight(bool val) {
	if (_increaseWebviewHeight.current() == val) return;
	_increaseWebviewHeight = val;
	save();
}

void AxSettings::setIncreaseWebviewWidth(bool val) {
	if (_increaseWebviewWidth.current() == val) return;
	_increaseWebviewWidth = val;
	save();
}

void AxSettings::setMaterialSwitches(bool val) {
	if (_materialSwitches.current() == val) return;
	_materialSwitches = val;
	AxUiSettings::setMaterialSwitches(val && glassFolders());
	RepaintApp();
	save();
}

void AxSettings::setRemoveMessageTail(bool val) {
	if (_removeMessageTail.current() == val) return;
	_removeMessageTail = val;
	save();
}

void AxSettings::setShowForwardsCount(bool val) {
	if (_showForwardsCount.current() == val) return;
	_showForwardsCount = val;
	save();
}

void AxSettings::setDisableNotificationsDelay(bool val) {
	if (_disableNotificationsDelay.current() == val) return;
	_disableNotificationsDelay = val;
	save();
}

void AxSettings::setLocalPremium(bool val) {
	if (_localPremium.current() == val) return;
	_localPremium = val;
	save();
}

void AxSettings::setShowChannelReactions(bool val) {
	if (_showChannelReactions.current() == val) return;
	_showChannelReactions = val;
	save();
}

void AxSettings::setShowGroupReactions(bool val) {
	if (_showGroupReactions.current() == val) return;
	_showGroupReactions = val;
	save();
}

void AxSettings::setShowPrivateChatReactions(bool val) {
	if (_showPrivateChatReactions.current() == val) return;
	_showPrivateChatReactions = val;
	save();
}

void AxSettings::setAppIcon(const QString &val) {
	if (_appIcon.current() == val) return;
	_appIcon = val;
	save();
}

void AxSettings::setSimpleQuotesAndReplies(bool val) {
	if (_simpleQuotesAndReplies.current() == val) return;
	_simpleQuotesAndReplies = val;
	save();
}

void AxSettings::setHideFastShare(bool val) {
	if (_hideFastShare.current() == val) return;
	_hideFastShare = val;
	save();
}

void AxSettings::setReplaceBottomInfoWithIcons(bool val) {
	if (_replaceBottomInfoWithIcons.current() == val) return;
	_replaceBottomInfoWithIcons = val;
	save();
}

void AxSettings::setDeletedMark(const QString &val) {
	if (_deletedMark.current() == val) return;
	_deletedMark = val;
	save();
}

void AxSettings::setEditedMark(const QString &val) {
	if (_editedMark.current() == val) return;
	_editedMark = val;
	save();
}

void AxSettings::setUnlimitedRecentStickers(bool val) {
	if (_unlimitedRecentStickers.current() == val) return;
	_unlimitedRecentStickers = val;
	save();
}

void AxSettings::setShowReactionsPanelInContextMenu(ContextMenuVisibility val) {
	if (_showReactionsPanelInContextMenu.current() == val) return;
	_showReactionsPanelInContextMenu = val;
	save();
}

void AxSettings::setShowViewsPanelInContextMenu(ContextMenuVisibility val) {
	if (_showViewsPanelInContextMenu.current() == val) return;
	_showViewsPanelInContextMenu = val;
	save();
}

void AxSettings::setShowHideMessageInContextMenu(ContextMenuVisibility val) {
	if (_showHideMessageInContextMenu.current() == val) return;
	_showHideMessageInContextMenu = val;
	save();
}

void AxSettings::setShowUserMessagesInContextMenu(ContextMenuVisibility val) {
	if (_showUserMessagesInContextMenu.current() == val) return;
	_showUserMessagesInContextMenu = val;
	save();
}

void AxSettings::setShowMessageDetailsInContextMenu(ContextMenuVisibility val) {
	if (_showMessageDetailsInContextMenu.current() == val) return;
	_showMessageDetailsInContextMenu = val;
	save();
}

void AxSettings::setShowRepeatMessageInContextMenu(ContextMenuVisibility val) {
	if (_showRepeatMessageInContextMenu.current() == val) return;
	_showRepeatMessageInContextMenu = val;
	save();
}

void AxSettings::setShowAddFilterInContextMenu(ContextMenuVisibility val) {
	if (_showAddFilterInContextMenu.current() == val) return;
	_showAddFilterInContextMenu = val;
	save();
}

void AxSettings::setShowAttachButtonInMessageField(bool val) {
	if (_showAttachButtonInMessageField.current() == val) return;
	_showAttachButtonInMessageField = val;
	save();
}

void AxSettings::setShowCommandsButtonInMessageField(bool val) {
	if (_showCommandsButtonInMessageField.current() == val) return;
	_showCommandsButtonInMessageField = val;
	save();
}

void AxSettings::setShowEmojiButtonInMessageField(bool val) {
	if (_showEmojiButtonInMessageField.current() == val) return;
	_showEmojiButtonInMessageField = val;
	save();
}

void AxSettings::setShowMicrophoneButtonInMessageField(bool val) {
	if (_showMicrophoneButtonInMessageField.current() == val) return;
	_showMicrophoneButtonInMessageField = val;
	save();
}

void AxSettings::setShowAutoDeleteButtonInMessageField(bool val) {
	if (_showAutoDeleteButtonInMessageField.current() == val) return;
	_showAutoDeleteButtonInMessageField = val;
	save();
}

void AxSettings::setShowGiftButtonInMessageField(bool val) {
	if (_showGiftButtonInMessageField.current() == val) return;
	_showGiftButtonInMessageField = val;
	save();
}

void AxSettings::setShowAiEditorButtonInMessageField(bool val) {
	if (_showAiEditorButtonInMessageField.current() == val) return;
	_showAiEditorButtonInMessageField = val;
	save();
}

void AxSettings::setShowAttachPopup(bool val) {
	if (_showAttachPopup.current() == val) return;
	_showAttachPopup = val;
	save();
}

void AxSettings::setShowEmojiPopup(bool val) {
	if (_showEmojiPopup.current() == val) return;
	_showEmojiPopup = val;
	save();
}

void AxSettings::setShowMyProfileInDrawer(bool val) {
	if (_showMyProfileInDrawer.current() == val) return;
	_showMyProfileInDrawer = val;
	save();
}

void AxSettings::setShowBotsInDrawer(bool val) {
	if (_showBotsInDrawer.current() == val) return;
	_showBotsInDrawer = val;
	save();
}

void AxSettings::setShowNewGroupInDrawer(bool val) {
	if (_showNewGroupInDrawer.current() == val) return;
	_showNewGroupInDrawer = val;
	save();
}

void AxSettings::setShowNewChannelInDrawer(bool val) {
	if (_showNewChannelInDrawer.current() == val) return;
	_showNewChannelInDrawer = val;
	save();
}

void AxSettings::setShowContactsInDrawer(bool val) {
	if (_showContactsInDrawer.current() == val) return;
	_showContactsInDrawer = val;
	save();
}

void AxSettings::setShowCallsInDrawer(bool val) {
	if (_showCallsInDrawer.current() == val) return;
	_showCallsInDrawer = val;
	save();
}

void AxSettings::setShowSavedMessagesInDrawer(bool val) {
	if (_showSavedMessagesInDrawer.current() == val) return;
	_showSavedMessagesInDrawer = val;
	save();
}

void AxSettings::setShowLReadToggleInDrawer(bool val) {
	if (_showLReadToggleInDrawer.current() == val) return;
	_showLReadToggleInDrawer = val;
	save();
}

void AxSettings::setShowSReadToggleInDrawer(bool val) {
	if (_showSReadToggleInDrawer.current() == val) return;
	_showSReadToggleInDrawer = val;
	save();
}

void AxSettings::setShowMoneyInDrawer(bool val) {
	if (_showMoneyInDrawer.current() == val) return;
	_showMoneyInDrawer = val;
	save();
}

void AxSettings::setShowNewsInDrawer(bool val) {
	if (_showNewsInDrawer.current() == val) return;
	_showNewsInDrawer = val;
	save();
}

void AxSettings::setShowNightModeToggleInDrawer(bool val) {
	if (_showNightModeToggleInDrawer.current() == val) return;
	_showNightModeToggleInDrawer = val;
	save();
}

void AxSettings::setShowGhostToggleInDrawer(bool val) {
	if (_showGhostToggleInDrawer.current() == val) return;
	_showGhostToggleInDrawer = val;
	save();
}

void AxSettings::setShowStreamerToggleInDrawer(bool val) {
	if (_showStreamerToggleInDrawer.current() == val) return;
	_showStreamerToggleInDrawer = val;
	save();
}

void AxSettings::setShowGhostToggleInTray(bool val) {
	if (_showGhostToggleInTray.current() == val) return;
	_showGhostToggleInTray = val;
	save();
}

void AxSettings::setShowStreamerToggleInTray(bool val) {
	if (_showStreamerToggleInTray.current() == val) return;
	_showStreamerToggleInTray = val;
	save();
}

void AxSettings::setMonoFont(const QString &val) {
	if (_monoFont.current() == val) return;
	_monoFont = val;
	// doesn't work because `static const auto family = ...`
	// AxUiSettings::setMonoFont(val);
	// repaintApp();
	save();
}

void AxSettings::setHideNotificationCounters(bool val) {
	if (_hideNotificationCounters.current() == val) return;
	_hideNotificationCounters = val;
	save();
}

void AxSettings::setHideNotificationBadge(bool val) {
	if (_hideNotificationBadge.current() == val) return;
	_hideNotificationBadge = val;
	Core::App().refreshApplicationIcon();
	Core::App().tray().updateIconCounters();
	Core::App().domain().notifyUnreadBadgeChanged();
	save();
}

void AxSettings::setGlassFolders(bool val) {
	if (_glassFolders.current() == val) {
		return;
	}
	_glassFolders = val;
	AxUiSettings::setAnimatedIconsEnabled(val);
	AxUiSettings::setMaterialSwitches(val && materialSwitches());
	RepaintApp();
	save();
}

void AxSettings::setHideAllChatsFolder(bool val) {
	if (_hideAllChatsFolder.current() == val) return;
	_hideAllChatsFolder = val;
	save();
}

void AxSettings::setChannelBottomButton(ChannelBottomButton val) {
	if (_channelBottomButton.current() == val) return;
	_channelBottomButton = val;
	save();
}

void AxSettings::setQuickAdminShortcuts(bool val) {
	if (_quickAdminShortcuts.current() == val) return;
	_quickAdminShortcuts = val;
	save();
}

void AxSettings::setDisableGreetingSticker(bool val) {
	if (_disableGreetingSticker.current() == val) return;
	_disableGreetingSticker = val;
	save();
}

void AxSettings::setAutoRunWidgets(bool val) {
	if (_autoRunWidgets.current() == val) return;
	_autoRunWidgets = val;
	save();
}

void AxSettings::setShowPeerId(PeerIdDisplay val) {
	if (_showPeerId.current() == val) return;
	_showPeerId = val;
	save();
}

void AxSettings::setShowMessageSeconds(bool val) {
	if (_showMessageSeconds.current() == val) return;
	_showMessageSeconds = val;
	save();
}

void AxSettings::setShowMessageShot(bool val) {
	if (_showMessageShot.current() == val) return;
	_showMessageShot = val;
	save();
}

void AxSettings::setFilterZalgo(bool val) {
	if (_filterZalgo.current() == val) return;
	_filterZalgo = val;
	save();
}

void AxSettings::setStickerConfirmation(bool val) {
	if (_stickerConfirmation.current() == val) return;
	_stickerConfirmation = val;
	save();
}

void AxSettings::setGifConfirmation(bool val) {
	if (_gifConfirmation.current() == val) return;
	_gifConfirmation = val;
	save();
}

void AxSettings::setVoiceConfirmation(bool val) {
	if (_voiceConfirmation.current() == val) return;
	_voiceConfirmation = val;
	save();
}

void AxSettings::setRoundConfirmation(bool val) {
	if (_roundConfirmation.current() == val) return;
	_roundConfirmation = val;
	save();
}

void AxSettings::setTranslationProvider(TranslationProvider val) {
	if ((val == TranslationProvider::Native)
		&& !Platform::IsTranslateProviderAvailable()) {
		val = TranslationProvider::Telegram;
	}
	if (_translationProvider.current() == val) return;
	_translationProvider = val;
	if (const auto manager = Ax::Translator::TranslateManager::currentInstance()) {
		manager->resetCache();
	}
	save();
}

void AxSettings::setAdaptiveCoverColor(bool val) {
	if (_adaptiveCoverColor.current() == val) return;
	_adaptiveCoverColor = val;
	save();
}

void AxSettings::setImproveLinkPreviews(bool val) {
	if (_improveLinkPreviews.current() == val) return;
	_improveLinkPreviews = val;
	save();
}

void AxSettings::setCrashReporting(bool val) {
	if (_crashReporting.current() == val) return;
	_crashReporting = val;
	save();
}

void AxSettings::setReduceNetworkActivity(bool val) {
	if (_reduceNetworkActivity.current() == val) return;
	_reduceNetworkActivity = val;
	save();
}

void AxSettings::setAvatarCorners(int val) {
	if (_avatarCorners.current() == val) return;
	_avatarCorners = val;
	AxUiSettings::setAvatarCorners(val);
	save();
}

void AxSettings::setSingleCornerRadius(bool val) {
	if (_singleCornerRadius.current() == val) return;
	_singleCornerRadius = val;
	RepaintApp();
	save();
}

void AxSettings::setStreamerMode(bool val) {
	if (_streamerMode.current() == val) return;
	_streamerMode = val;
	AxFeatures::StreamerMode::apply(val);
	save();
}

void to_json(nlohmann::json &j, const AxSettings &s) {
	auto ghostAccounts = nlohmann::json::object();
	for (const auto &[key, value] : s._ghostAccounts) {
		ghostAccounts[std::to_string(key)] = *value;
	}

	j = nlohmann::json{
		{"ghostModeSettings", ghostAccounts},
		{"useGlobalGhostMode", s._useGlobalGhostMode.current()},
		{"saveDeletedMessages", s._saveDeletedMessages.current()},
		{"archiveMediaLimitMb", s._archiveMediaLimitMb.current()},
		{"saveMessagesHistory", s._saveMessagesHistory.current()},
		{"saveForBots", s._saveForBots.current()},
		{"shadowBanIds", s._shadowBanIds},
		{"filtersEnabled", s._filtersEnabled.current()},
		{"filtersEnabledInChats", s._filtersEnabledInChats.current()},
		{"hideFromBlocked", s._hideFromBlocked.current()},
		{"semiTransparentDeletedMessages", s._semiTransparentDeletedMessages.current()},
		{"disableAds", s._disableAds.current()},
		{"disableStories", s._disableStories.current()},
		{"disableCustomBackgrounds", s._disableCustomBackgrounds.current()},
		{"hidePremiumStatuses", s._hidePremiumStatuses.current()},
		{"showOnlyAddedEmojisAndStickers", s._showOnlyAddedEmojisAndStickers.current()},
		{"collapseSimilarChannels", s._collapseSimilarChannels.current()},
		{"hideSimilarChannels", s._hideSimilarChannels.current()},
		{"messageBubbleRadius", s._messageBubbleRadius.current()},
		{"disableOpenLinkWarning", s._disableOpenLinkWarning.current()},
		{"wideMultiplier", s._wideMultiplier.current()},
		{"spoofWebviewAsAndroid", s._spoofWebviewAsAndroid.current()},
		{"increaseWebviewHeight", s._increaseWebviewHeight.current()},
		{"increaseWebviewWidth", s._increaseWebviewWidth.current()},
		{"materialSwitches", s._materialSwitches.current()},
		{"removeMessageTail", s._removeMessageTail.current()},
		{"showForwardsCount", s._showForwardsCount.current()},
		{"disableNotificationsDelay", s._disableNotificationsDelay.current()},
		{"localPremium", s._localPremium.current()},
		{"showChannelReactions", s._showChannelReactions.current()},
		{"showGroupReactions", s._showGroupReactions.current()},
		{"showPrivateChatReactions", s._showPrivateChatReactions.current()},
		{"appIcon", s._appIcon.current()},
		{"simpleQuotesAndReplies", s._simpleQuotesAndReplies.current()},
		{"hideFastShare", s._hideFastShare.current()},
		{"replaceBottomInfoWithIcons", s._replaceBottomInfoWithIcons.current()},
		{"deletedMark", s._deletedMark.current()},
		{"editedMark", s._editedMark.current()},
		{"unlimitedRecentStickers", s._unlimitedRecentStickers.current()},
		{"showReactionsPanelInContextMenu", s._showReactionsPanelInContextMenu.current()},
		{"showViewsPanelInContextMenu", s._showViewsPanelInContextMenu.current()},
		{"showHideMessageInContextMenu", s._showHideMessageInContextMenu.current()},
		{"showUserMessagesInContextMenu", s._showUserMessagesInContextMenu.current()},
		{"showMessageDetailsInContextMenu", s._showMessageDetailsInContextMenu.current()},
		{"showRepeatMessageInContextMenu", s._showRepeatMessageInContextMenu.current()},
		{"showAddFilterInContextMenu", s._showAddFilterInContextMenu.current()},
		{"showAttachButtonInMessageField", s._showAttachButtonInMessageField.current()},
		{"showCommandsButtonInMessageField", s._showCommandsButtonInMessageField.current()},
		{"showEmojiButtonInMessageField", s._showEmojiButtonInMessageField.current()},
		{"showMicrophoneButtonInMessageField", s._showMicrophoneButtonInMessageField.current()},
		{"showAutoDeleteButtonInMessageField", s._showAutoDeleteButtonInMessageField.current()},
		{"showGiftButtonInMessageField", s._showGiftButtonInMessageField.current()},
		{"showAiEditorButtonInMessageField", s._showAiEditorButtonInMessageField.current()},
		{"showAttachPopup", s._showAttachPopup.current()},
		{"showEmojiPopup", s._showEmojiPopup.current()},
		{"showMyProfileInDrawer", s._showMyProfileInDrawer.current()},
		{"showBotsInDrawer", s._showBotsInDrawer.current()},
		{"showNewGroupInDrawer", s._showNewGroupInDrawer.current()},
		{"showNewChannelInDrawer", s._showNewChannelInDrawer.current()},
		{"showContactsInDrawer", s._showContactsInDrawer.current()},
		{"showCallsInDrawer", s._showCallsInDrawer.current()},
		{"showSavedMessagesInDrawer", s._showSavedMessagesInDrawer.current()},
		{"showLReadToggleInDrawer", s._showLReadToggleInDrawer.current()},
		{"showSReadToggleInDrawer", s._showSReadToggleInDrawer.current()},
		{"showMoneyInDrawer", s._showMoneyInDrawer.current()},
		{"showNewsInDrawer", s._showNewsInDrawer.current()},
		{"showNightModeToggleInDrawer", s._showNightModeToggleInDrawer.current()},
		{"showGhostToggleInDrawer", s._showGhostToggleInDrawer.current()},
		{"showStreamerToggleInDrawer", s._showStreamerToggleInDrawer.current()},
		{"showGhostToggleInTray", s._showGhostToggleInTray.current()},
		{"showStreamerToggleInTray", s._showStreamerToggleInTray.current()},
		{"monoFont", s._monoFont.current()},
		{"hideNotificationCounters", s._hideNotificationCounters.current()},
		{"hideNotificationBadge", s._hideNotificationBadge.current()},
		{"glassFolders", s._glassFolders.current()},
		{"hideAllChatsFolder", s._hideAllChatsFolder.current()},
		{"channelBottomButton", s._channelBottomButton.current()},
		{"quickAdminShortcuts", s._quickAdminShortcuts.current()},
		{"disableGreetingSticker", s._disableGreetingSticker.current()},
		{"autoRunWidgets", s._autoRunWidgets.current()},
		{"showPeerId", s._showPeerId.current()},
		{"showMessageSeconds", s._showMessageSeconds.current()},
		{"showMessageShot", s._showMessageShot.current()},
		{"filterZalgo", s._filterZalgo.current()},
		{"stickerConfirmation", s._stickerConfirmation.current()},
		{"gifConfirmation", s._gifConfirmation.current()},
		{"voiceConfirmation", s._voiceConfirmation.current()},
		{"roundConfirmation", s._roundConfirmation.current()},
		{"translationProvider", s._translationProvider.current()},
		{"adaptiveCoverColor", s._adaptiveCoverColor.current()},
		{"improveLinkPreviews", s._improveLinkPreviews.current()},
		{"crashReporting", s._crashReporting.current()},
		{"reduceNetworkActivity", s._reduceNetworkActivity.current()},
		{"avatarCorners", s._avatarCorners.current()},
		{"singleCornerRadius", s._singleCornerRadius.current()},
		{"streamerMode", s._streamerMode.current()},
		{"messageShotSettings", s._messageShotSettings}
	};
}

void from_json(const nlohmann::json &j, AxSettings &s) {
	AxSettings defaults;

	const auto ghostModeSettings = j.find("ghostModeSettings");
	if (ghostModeSettings != j.end() && ghostModeSettings->is_object()) {
		for (const auto &[key, value] : ghostModeSettings->items()) {
			auto ok = false;
			const auto userId = QString::fromStdString(key).toULongLong(&ok);
			if (!ok) {
				continue;
			}
			auto &account = s._ghostAccounts[userId];
			if (!account) {
				account = std::make_unique<GhostModeAccountSettings>();
			}
			from_json(value, *account);
		}
	}

	s._useGlobalGhostMode = ValueOr(j, "useGlobalGhostMode", defaults._useGlobalGhostMode.current());
	s._saveDeletedMessages = ValueOr(j, "saveDeletedMessages", defaults._saveDeletedMessages.current());
	s._saveMessagesHistory = ValueOr(j, "saveMessagesHistory", defaults._saveMessagesHistory.current());
	s._saveForBots = ValueOr(j, "saveForBots", defaults._saveForBots.current());
	s._shadowBanIds = ValueOr(j, "shadowBanIds", defaults._shadowBanIds);
	s._filtersEnabled = ValueOr(j, "filtersEnabled", defaults._filtersEnabled.current());
	s._filtersEnabledInChats = ValueOr(j, "filtersEnabledInChats", defaults._filtersEnabledInChats.current());
	s._hideFromBlocked = ValueOr(j, "hideFromBlocked", defaults._hideFromBlocked.current());
	s._semiTransparentDeletedMessages = ValueOr(j, "semiTransparentDeletedMessages", defaults._semiTransparentDeletedMessages.current());
	s._disableAds = ValueOr(j, "disableAds", defaults._disableAds.current());
	s._disableStories = ValueOr(j, "disableStories", defaults._disableStories.current());
	s._disableCustomBackgrounds = ValueOr(j, "disableCustomBackgrounds", defaults._disableCustomBackgrounds.current());
	s._hidePremiumStatuses = ValueOr(j, "hidePremiumStatuses", defaults._hidePremiumStatuses.current());
	s._showOnlyAddedEmojisAndStickers = ValueOr(j, "showOnlyAddedEmojisAndStickers", defaults._showOnlyAddedEmojisAndStickers.current());
	s._collapseSimilarChannels = ValueOr(j, "collapseSimilarChannels", defaults._collapseSimilarChannels.current());
	s._hideSimilarChannels = ValueOr(j, "hideSimilarChannels", defaults._hideSimilarChannels.current());
	s._messageBubbleRadius = ValueOr(j, "messageBubbleRadius", defaults._messageBubbleRadius.current());
	s._disableOpenLinkWarning = ValueOr(j, "disableOpenLinkWarning", defaults._disableOpenLinkWarning.current());
	s._wideMultiplier = ValueOr(j, "wideMultiplier", defaults._wideMultiplier.current());
	s._spoofWebviewAsAndroid = ValueOr(j, "spoofWebviewAsAndroid", defaults._spoofWebviewAsAndroid.current());
	s._increaseWebviewHeight = ValueOr(j, "increaseWebviewHeight", defaults._increaseWebviewHeight.current());
	s._increaseWebviewWidth = ValueOr(j, "increaseWebviewWidth", defaults._increaseWebviewWidth.current());
	s._materialSwitches = ValueOr(j, "materialSwitches", defaults._materialSwitches.current());
	s._removeMessageTail = ValueOr(j, "removeMessageTail", defaults._removeMessageTail.current());
	s._showForwardsCount = ValueOr(j, "showForwardsCount", defaults._showForwardsCount.current());
	s._disableNotificationsDelay = ValueOr(j, "disableNotificationsDelay", defaults._disableNotificationsDelay.current());
	s._localPremium = ValueOr(j, "localPremium", defaults._localPremium.current());
	s._showChannelReactions = ValueOr(j, "showChannelReactions", defaults._showChannelReactions.current());
	s._showGroupReactions = ValueOr(j, "showGroupReactions", defaults._showGroupReactions.current());
	s._showPrivateChatReactions = ValueOr(j, "showPrivateChatReactions", defaults._showPrivateChatReactions.current());
	s._appIcon = ValueOr(j, "appIcon", defaults._appIcon.current());
	s._simpleQuotesAndReplies = ValueOr(j, "simpleQuotesAndReplies", defaults._simpleQuotesAndReplies.current());
	s._hideFastShare = ValueOr(j, "hideFastShare", defaults._hideFastShare.current());
	s._replaceBottomInfoWithIcons = ValueOr(j, "replaceBottomInfoWithIcons", defaults._replaceBottomInfoWithIcons.current());
	s._deletedMark = ValueOr(j, "deletedMark", defaults._deletedMark.current());
	s._editedMark = ValueOr(j, "editedMark", defaults._editedMark.current());
	s._unlimitedRecentStickers = ValueOr(j, "unlimitedRecentStickers", defaults._unlimitedRecentStickers.current());
	s._showReactionsPanelInContextMenu = ValueOr(j, "showReactionsPanelInContextMenu", defaults._showReactionsPanelInContextMenu.current());
	s._showViewsPanelInContextMenu = ValueOr(j, "showViewsPanelInContextMenu", defaults._showViewsPanelInContextMenu.current());
	s._showHideMessageInContextMenu = ValueOr(j, "showHideMessageInContextMenu", defaults._showHideMessageInContextMenu.current());
	s._showUserMessagesInContextMenu = ValueOr(j, "showUserMessagesInContextMenu", defaults._showUserMessagesInContextMenu.current());
	s._showMessageDetailsInContextMenu = ValueOr(j, "showMessageDetailsInContextMenu", defaults._showMessageDetailsInContextMenu.current());
	s._showRepeatMessageInContextMenu = ValueOr(j, "showRepeatMessageInContextMenu", defaults._showRepeatMessageInContextMenu.current());
	s._showAddFilterInContextMenu = ValueOr(j, "showAddFilterInContextMenu", defaults._showAddFilterInContextMenu.current());
	s._showAttachButtonInMessageField = ValueOr(j, "showAttachButtonInMessageField", defaults._showAttachButtonInMessageField.current());
	s._showCommandsButtonInMessageField = ValueOr(j, "showCommandsButtonInMessageField", defaults._showCommandsButtonInMessageField.current());
	s._showEmojiButtonInMessageField = ValueOr(j, "showEmojiButtonInMessageField", defaults._showEmojiButtonInMessageField.current());
	s._showMicrophoneButtonInMessageField = ValueOr(j, "showMicrophoneButtonInMessageField", defaults._showMicrophoneButtonInMessageField.current());
	s._showAutoDeleteButtonInMessageField = ValueOr(j, "showAutoDeleteButtonInMessageField", defaults._showAutoDeleteButtonInMessageField.current());
	s._showGiftButtonInMessageField = ValueOr(j, "showGiftButtonInMessageField", defaults._showGiftButtonInMessageField.current());
	s._showAiEditorButtonInMessageField = ValueOr(j, "showAiEditorButtonInMessageField", defaults._showAiEditorButtonInMessageField.current());
	s._showAttachPopup = ValueOr(j, "showAttachPopup", defaults._showAttachPopup.current());
	s._showEmojiPopup = ValueOr(j, "showEmojiPopup", defaults._showEmojiPopup.current());
	s._showMyProfileInDrawer = ValueOr(j, "showMyProfileInDrawer", defaults._showMyProfileInDrawer.current());
	s._showBotsInDrawer = ValueOr(j, "showBotsInDrawer", defaults._showBotsInDrawer.current());
	s._showNewGroupInDrawer = ValueOr(j, "showNewGroupInDrawer", defaults._showNewGroupInDrawer.current());
	s._showNewChannelInDrawer = ValueOr(j, "showNewChannelInDrawer", defaults._showNewChannelInDrawer.current());
	s._showContactsInDrawer = ValueOr(j, "showContactsInDrawer", defaults._showContactsInDrawer.current());
	s._showCallsInDrawer = ValueOr(j, "showCallsInDrawer", defaults._showCallsInDrawer.current());
	s._showSavedMessagesInDrawer = ValueOr(j, "showSavedMessagesInDrawer", defaults._showSavedMessagesInDrawer.current());
	s._showLReadToggleInDrawer = ValueOr(j, "showLReadToggleInDrawer", defaults._showLReadToggleInDrawer.current());
	s._showSReadToggleInDrawer = ValueOr(j, "showSReadToggleInDrawer", defaults._showSReadToggleInDrawer.current());
	s._showMoneyInDrawer = ValueOr(j, "showMoneyInDrawer", defaults._showMoneyInDrawer.current());
	s._showNewsInDrawer = ValueOr(j, "showNewsInDrawer", defaults._showNewsInDrawer.current());
	s._showNightModeToggleInDrawer = ValueOr(j, "showNightModeToggleInDrawer", defaults._showNightModeToggleInDrawer.current());
	s._showGhostToggleInDrawer = ValueOr(j, "showGhostToggleInDrawer", defaults._showGhostToggleInDrawer.current());
	s._showStreamerToggleInDrawer = ValueOr(j, "showStreamerToggleInDrawer", defaults._showStreamerToggleInDrawer.current());
	s._showGhostToggleInTray = ValueOr(j, "showGhostToggleInTray", defaults._showGhostToggleInTray.current());
	s._showStreamerToggleInTray = ValueOr(j, "showStreamerToggleInTray", defaults._showStreamerToggleInTray.current());
	s._monoFont = ValueOr(j, "monoFont", defaults._monoFont.current());
	s._hideNotificationCounters = ValueOr(j, "hideNotificationCounters", defaults._hideNotificationCounters.current());
	s._hideNotificationBadge = ValueOr(j, "hideNotificationBadge", defaults._hideNotificationBadge.current());
	s._hideAllChatsFolder = ValueOr(j, "hideAllChatsFolder", defaults._hideAllChatsFolder.current());
	s._channelBottomButton = ValueOr(j, "channelBottomButton", defaults._channelBottomButton.current());
	s._quickAdminShortcuts = ValueOr(j, "quickAdminShortcuts", defaults._quickAdminShortcuts.current());
	s._disableGreetingSticker = ValueOr(j, "disableGreetingSticker", defaults._disableGreetingSticker.current());
	s._autoRunWidgets = ValueOr(j, "autoRunWidgets", defaults._autoRunWidgets.current());
	s._showPeerId = ValueOr(j, "showPeerId", defaults._showPeerId.current());
	s._showMessageSeconds = ValueOr(j, "showMessageSeconds", defaults._showMessageSeconds.current());
	s._showMessageShot = ValueOr(j, "showMessageShot", defaults._showMessageShot.current());
	s._filterZalgo = ValueOr(j, "filterZalgo", defaults._filterZalgo.current());
	s._stickerConfirmation = ValueOr(j, "stickerConfirmation", defaults._stickerConfirmation.current());
	s._gifConfirmation = ValueOr(j, "gifConfirmation", defaults._gifConfirmation.current());
	s._voiceConfirmation = ValueOr(j, "voiceConfirmation", defaults._voiceConfirmation.current());
	s._roundConfirmation = ValueOr(j, "roundConfirmation", defaults._roundConfirmation.current());
	s._translationProvider = ValueOr(j, "translationProvider", defaults._translationProvider.current());
	s._adaptiveCoverColor = ValueOr(j, "adaptiveCoverColor", defaults._adaptiveCoverColor.current());
	s._improveLinkPreviews = ValueOr(j, "improveLinkPreviews", defaults._improveLinkPreviews.current());
	s._crashReporting = ValueOr(j, "crashReporting", defaults._crashReporting.current());
	s._reduceNetworkActivity = ValueOr(j, "reduceNetworkActivity", defaults._reduceNetworkActivity.current());
	s._avatarCorners = ValueOr(j, "avatarCorners", defaults._avatarCorners.current());
	s._singleCornerRadius = ValueOr(j, "singleCornerRadius", defaults._singleCornerRadius.current());
	s._streamerMode = ValueOr(j, "streamerMode", defaults._streamerMode.current());
	const auto mediaLimit = ValueOr(j, "archiveMediaLimitMb", defaults._archiveMediaLimitMb.current());
	s._archiveMediaLimitMb = (mediaLimit == -1 || mediaLimit == 0 || mediaLimit == 512 || mediaLimit == 2048 || mediaLimit == 5120 || mediaLimit == 10240) ? mediaLimit : 5120;
	s._glassFolders = ValueOr(j, "glassFolders", defaults._glassFolders.current());

	const auto messageShotSettings = j.find("messageShotSettings");
	if (messageShotSettings != j.end() && messageShotSettings->is_object()) {
		from_json(*messageShotSettings, s._messageShotSettings);
	}
}
