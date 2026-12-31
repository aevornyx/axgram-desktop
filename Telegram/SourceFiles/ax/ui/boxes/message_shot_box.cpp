// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#include "ax/ui/boxes/message_shot_box.h"

#include "ax/ax_settings.h"
#include "ax/ui/boxes/theme_selector_box.h"
#include "ax/ui/components/image_view.h"
#include "ax/utils/telegram_helpers.h"
#include "boxes/abstract_box.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_todo_list.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang_auto.h"
#include "main/main_session.h"
#include "settings/settings_common.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/vertical_list.h"

#include "styles/style_ax_styles.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <memory>
#include <QFileDialog>
#include <QGuiApplication>

MessageShotBox::MessageShotBox(
	QWidget *parent,
	AxFeatures::MessageShot::ShotConfig config)
: _config(std::move(config)) {
}

void MessageShotBox::prepare() {
	setupContent();
}

void MessageShotBox::setupContent() {
	_selectedPalette = AxFeatures::MessageShot::getPersistedPalette();
	if (!_selectedPalette) {
		_selectedPalette = std::make_shared<style::palette>();
	}
	AxFeatures::MessageShot::setPersistedPalette(_selectedPalette);

	AxFeatures::MessageShot::ensureChatThemesRefreshed();

	auto &settings = AxSettings::getInstance();
	auto &shotSettings = settings.messageShotSettings();
	const auto savedSimpleQuotesAndReplies = settings.simpleQuotesAndReplies();
	settings.setSimpleQuotesAndReplies(!shotSettings.showColorfulReplies());

	using namespace Settings;

	auto savedThemeApplyResult = AxFeatures::MessageShot::SavedThemeApplyResult::Failed;
	const auto hasSavedTheme = shotSettings.embeddedThemeType() != -1
		|| shotSettings.cloudThemeId() != 0;
	if (hasSavedTheme) {
		savedThemeApplyResult = AxFeatures::MessageShot::applySavedThemePalette(
			_selectedPalette,
			nullptr);
		if (savedThemeApplyResult != AxFeatures::MessageShot::SavedThemeApplyResult::Failed) {
			_config.st = std::make_shared<Ui::ChatStyle>(_selectedPalette.get());
		} else {
			shotSettings.clearTheme();
			AxFeatures::MessageShot::setPersistedBackground(std::nullopt);
			_config.st = std::make_shared<Ui::ChatStyle>(_config.controller->chatStyle());
		}
	}

	AxFeatures::MessageShot::setShotConfig(_config);

	_config.controller->session().data().itemRemoved(
	) | rpl::filter([=](not_null<const HistoryItem*> item) {
		return ranges::any_of(_config.messages, [&](const auto &message) {
			return (message.get() == item.get());
		});
	}) | rpl::on_next([=] {
		closeBox();
	}, lifetime());

	setTitle(tr::ax_MessageShotTopBarText());

	auto wrap = object_ptr<Ui::VerticalLayout>(this);
	const auto content = wrap.data();
	setInnerWidget(object_ptr<Ui::OverrideMargins>(this, std::move(wrap)));

	AddSubsectionTitle(content, tr::ax_MessageShotPreview());

	const auto imageView = content->add(object_ptr<ImageView>(content));

	AddDivider(content);
	AddSkip(content);
	AddSubsectionTitle(content, tr::ax_MessageShotPreferences());

	auto hasReactions = false;
	auto hasReplies = false;
	auto hasHeaderDecorations = false;
	auto hasSpoilers = false;
	for (const auto &item : _config.messages) {
		if (!hasReactions && !item->reactions().empty()) {
			hasReactions = true;
		}
		if (!hasReplies) {
			if (item->replyTo().replying()
				|| (item->media() && item->media()->webpage())) {
				hasReplies = true;
			}
		}
		if (!hasSpoilers) {
			for (const auto &entity : item->originalText().entities) {
				if (entity.type() == EntityType::Spoiler) {
					hasSpoilers = true;
					break;
				}
			}
			if (!hasSpoilers && item->media()) {
				if (item->media()->hasSpoiler()) {
					hasSpoilers = true;
				} else if (const auto todoList = item->media()->todolist()) {
					for (const auto &entity : todoList->title.entities) {
						if (entity.type() == EntityType::Spoiler) {
							hasSpoilers = true;
							break;
						}
					}
					if (!hasSpoilers) {
						for (const auto &task : todoList->items) {
							for (const auto &entity : task.text.entities) {
								if (entity.type() == EntityType::Spoiler) {
									hasSpoilers = true;
									break;
								}
							}
							if (hasSpoilers) {
								break;
							}
						}
					}
				}
			}
		}
		if (!hasHeaderDecorations) {
			const auto drawChannelBadge = [&] {
				if (item->isDiscussionPost()) {
					return true;
				} else if (item->author()->isMegagroup()) {
					if (const auto signedInfo = item->Get<HistoryMessageSigned>()) {
						if (!signedInfo->viaBusinessBot) {
							return false;
						}
					}
				}
				return item->history()->peer->isMegagroup()
					&& item->author()->isChannel()
					&& !item->out();
			}();

			auto badgeText = QString();
			if (item->isDiscussionPost()) {
				badgeText = tr::lng_channel_badge(tr::now);
			} else if (item->author()->isMegagroup()) {
				if (const auto signedInfo = item->Get<HistoryMessageSigned>()) {
					if (!signedInfo->viaBusinessBot) {
						badgeText = signedInfo->author;
					}
				}
			} else if (drawChannelBadge) {
				badgeText = tr::lng_channel_badge(tr::now);
			} else if (const auto chat = item->history()->peer->asChat()) {
				if (const auto user = item->author()->asUser()) {
					const auto rank = chat->memberRanks.find(peerToUser(user->id));
					if (rank != chat->memberRanks.end()) {
						badgeText = rank->second;
					}
				}
			} else if (const auto channel = item->history()->peer->asMegagroup()) {
				if (const auto user = item->author()->asUser()) {
					const auto info = channel->mgInfo.get();
					const auto userId = peerToUser(user->id);
					const auto isCreator = info && (info->creator == user);
					const auto isAdmin = info && info->admins.contains(userId);
					if (isCreator || isAdmin) {
						const auto rank = info->memberRanks.find(userId);
						if (rank != info->memberRanks.end()
							&& !rank->second.isEmpty()) {
							badgeText = rank->second;
						} else if (isCreator) {
							badgeText = tr::lng_owner_badge(tr::now);
						} else {
							badgeText = tr::lng_admin_badge(tr::now);
						}
					} else {
						badgeText = item->fromRank();
					}
				}
			}

			hasHeaderDecorations = drawChannelBadge
				|| !badgeText.isEmpty()
				|| (item->boostsApplied() > 0);
		}
		if (hasReactions
			&& hasReplies
			&& hasHeaderDecorations
			&& hasSpoilers) {
			break;
		}
	}

	const auto firstPreviewLatch = std::make_shared<TimedCountDownLatch>(1);
	const auto generation = content->lifetime().make_state<int>(0);
	const auto weak = base::make_weak(this);

	const auto updatePreview = [=] {
		const auto currentGeneration = ++(*generation);
		imageView->setBackground(
			AxSettings::getInstance().messageShotSettings().showBackground()
				? Fn<QImage(QSize)>([=](QSize size) {
					return AxFeatures::MessageShot::renderBackground(
						_config.controller,
						size);
				})
				: nullptr);
		AxFeatures::MessageShot::Make(this, _config, [=](
				const QImage &image,
				bool final) {
			if (!weak || currentGeneration != *generation) {
				return;
			}

			if (final || imageView->getImage().isNull()) {
				imageView->setImage(image);
			}
			firstPreviewLatch->countDown();
		});
	};

	if (savedThemeApplyResult
			== AxFeatures::MessageShot::SavedThemeApplyResult::AwaitingAsync) {
		AxFeatures::MessageShot::subscribeToCloudThemeLoad(
			_config.controller,
			_selectedPalette,
			[=] {
				if (!weak) {
					return;
				}
				_config.st = std::make_shared<Ui::ChatStyle>(
					_selectedPalette.get());
				updatePreview();
			});
	}

	const auto selectedTheme
		= content->lifetime().make_state<rpl::variable<QString>>(
			AxFeatures::MessageShot::resolveThemeName());

	AddButtonWithLabel(
		content,
		tr::ax_MessageShotTheme(),
		selectedTheme->value(),
		st::settingsButtonNoIcon
	)->addClickHandler([=] {
		AxFeatures::MessageShot::setChoosingTheme(true);

		auto box = Box<ThemeSelectorBox>(_config.controller);
		box->paletteSelected(
		) | rpl::on_next([=](const style::palette &palette) {
			_selectedPalette->reset();
			_selectedPalette->load(palette.save());

			_config.st = std::make_shared<Ui::ChatStyle>(
				_selectedPalette.get());

			using namespace AxFeatures::MessageShot;
			auto &shot = AxSettings::getInstance().messageShotSettings();
			const auto embedded = getSelectedFromDefault();
			const auto cloud = getSelectedFromCustom();
			if (cloud.has_value()) {
				const auto accountId
					= _config.controller->session().userId().bare;
				shot.setCloudTheme(
					accountId,
					cloud->id,
					cloud->accessHash,
					cloud->documentId,
					cloud->title);
				persistChosenBackground();
			} else if (embedded != Window::Theme::EmbeddedType(-1)) {
				const auto color = getSelectedColorFromDefault();
				shot.setEmbeddedTheme(
					static_cast<int>(embedded),
					color ? color->rgb() : 0);
				persistChosenBackground();
			} else {
				shot.clearTheme();
				setPersistedBackground(std::nullopt);
			}

			updatePreview();
		}, content->lifetime());

		box->themeNameChanged(
		) | rpl::on_next([=](const QString &name) {
			selectedTheme->force_assign(name);
		}, content->lifetime());

		box->boxClosing(
		) | rpl::on_next([=] {
			AxFeatures::MessageShot::setChoosingTheme(false);
		}, content->lifetime());

		Ui::show(std::move(box), Ui::LayerOption::KeepOther);
	});

	const auto addToggle = [&](
			rpl::producer<QString> title,
			bool initial,
			Fn<void(bool)> apply) {
		const auto toggle = AddButtonWithIcon(
			content,
			std::move(title),
			st::settingsButtonNoIcon);
		toggle->toggleOn(
			rpl::single(initial)
		)->toggledValue(
		) | rpl::skip(1) | rpl::on_next([=](bool enabled) {
			apply(enabled);
			updatePreview();
		}, content->lifetime());
		return toggle;
	};

	addToggle(
		tr::ax_MessageShotShowBackground(),
		shotSettings.showBackground(),
		[](bool enabled) {
			auto &shot = AxSettings::getInstance().messageShotSettings();
			shot.setShowBackground(enabled);
		});

	auto latestToggle = addToggle(
		tr::ax_MessageShotShowDate(),
		shotSettings.showDate(),
		[](bool enabled) {
			auto &shot = AxSettings::getInstance().messageShotSettings();
			shot.setShowDate(enabled);
		});

	if (hasReactions) {
		latestToggle = addToggle(
			tr::ax_MessageShotShowReactions(),
			shotSettings.showReactions(),
			[](bool enabled) {
				auto &shot = AxSettings::getInstance().messageShotSettings();
				shot.setShowReactions(enabled);
			});
	}

	if (hasHeaderDecorations) {
		latestToggle = addToggle(
			tr::ax_MessageShotShowHeaderDecorations(),
			shotSettings.showHeaderDecorations(),
			[](bool enabled) {
				auto &shot = AxSettings::getInstance().messageShotSettings();
				shot.setShowHeaderDecorations(enabled);
			});
	}

	if (hasReplies) {
		latestToggle = addToggle(
			tr::ax_MessageShotShowColorfulReplies(),
			shotSettings.showColorfulReplies(),
			[=](bool enabled) {
				auto &currentSettings = AxSettings::getInstance();
				currentSettings.messageShotSettings().setShowColorfulReplies(
					enabled);
				currentSettings.setSimpleQuotesAndReplies(!enabled);

				_config.st = std::make_shared<Ui::ChatStyle>(
					_config.st.get());
			});
	}

	if (hasSpoilers) {
		latestToggle = addToggle(
			tr::ax_MessageShotRevealSpoilers(),
			shotSettings.revealSpoilers(),
			[](bool enabled) {
				auto &shot = AxSettings::getInstance().messageShotSettings();
				shot.setRevealSpoilers(enabled);
			});
	}

	AddSkip(content);

	const auto exportImage = [=] {
		auto image = imageView->getImage();
		if (!AxSettings::getInstance().messageShotSettings().showBackground()) {
			return image;
		}
		auto result = AxFeatures::MessageShot::renderBackground(
			_config.controller,
			image.size() / style::DevicePixelRatio());
		QPainter(&result).drawImage(0, 0, image);
		return result;
	};

	addButton(tr::ax_MessageShotSave(), [=] {
		const auto image = exportImage();
		const auto path = QFileDialog::getSaveFileName(
			this,
			tr::lng_save_file(tr::now),
			QString(),
			u"*.png"_q);

		if (!path.isEmpty()) {
			image.save(path);
		}

		_tookShot = true;
		closeBox();
	});
	addButton(tr::ax_MessageShotCopy(), [=] {
		QGuiApplication::clipboard()->setImage(exportImage());
		_config.controller->showToast({
			.text = { tr::ax_MessageShotCopiedToast(tr::now) },
			.iconLottie = u"toast/copy"_q,
			.iconLottieSize = st::toastLottieIconSize,
			.attach = RectPart::Top,
		});

		_tookShot = true;
		closeBox();
	});

	updatePreview();
	firstPreviewLatch->await(std::chrono::seconds(1));

	const auto boxWidth = imageView->getImage().width()
			/ style::DevicePixelRatio()
		+ (st::boxPadding.left() + st::boxPadding.right()) * 4;

	boxClosing() | rpl::on_next([=] {
		AxFeatures::MessageShot::resetCustomSelected();
		AxFeatures::MessageShot::resetDefaultSelected();
		AxFeatures::MessageShot::resetShotConfig();

		AxSettings::getInstance().setSimpleQuotesAndReplies(
			savedSimpleQuotesAndReplies);
	}, content->lifetime());

	setDimensionsToContent(boxWidth, content);

	scrollToWidget(latestToggle);
}
