// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#include "ax/ui/message_history/history_item.h"

#include "api/api_text_entities.h"
#include "ax/data/entities.h"
#include "ax/data/media_storage.h"
#include "ax/ui/message_history/history_inner.h"
#include "ax/utils/ax_mapper.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/click_handler_types.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_file_origin.h"
#include "data/data_forum_topic.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/view/history_view_element.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "ui/text/text_utilities.h"
#include "ui/basic_click_handlers.h"

namespace MessageHistory {

OwnedItem::OwnedItem(std::nullptr_t) {
}

OwnedItem::OwnedItem(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<HistoryItem*> data,
	AxMessageBase archive)
	: _data(data), _view(_data->createView(delegate)), _archive(std::move(archive)) {
}

OwnedItem::OwnedItem(OwnedItem &&other)
	: _data(base::take(other._data)), _view(base::take(other._view)), _archive(std::move(other._archive)) {
}

OwnedItem &OwnedItem::operator=(OwnedItem &&other) {
	_data = base::take(other._data);
	_view = base::take(other._view);
	_archive = std::move(other._archive);
	return *this;
}

OwnedItem::~OwnedItem() {
	clearView();
	if (_data) {
		_data->destroy();
	}
}

void OwnedItem::refreshView(
	not_null<HistoryView::ElementDelegate*> delegate) {
	const auto previous = std::move(_view);
	_view = _data->createView(delegate, previous.get());
}

void OwnedItem::clearView() {
	_view = nullptr;
}

void GenerateItems(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<History*> history,
	const AxMessageBase &message,
	Fn<void(OwnedItem item, TimeId sentDate, MsgId)> callback) {
	const auto owner = &history->owner();
	const auto from = [&]() -> PeerData* {
		if (const auto user = owner->userLoaded(message.fromId)) {
			return user;
		} else if (const auto channel = owner->channelLoaded(message.fromId)) {
			return channel;
		}
		return owner->chatLoaded(message.fromId);
	}();
	const auto date = message.entityCreateDate;
	const auto addPart = [&](
		not_null<HistoryItem*> item,
		TimeId sentDate = 0,
		MsgId realId = MsgId())
	{
		return callback(OwnedItem(delegate, item, message), sentDate, realId);
	};

	const auto makeSimpleTextMessage = [&](TextWithEntities &&text) {
		auto flags = MessageFlags(MessageFlag::AdminLogEntry);
		if (from) {
			flags |= MessageFlag::HasFromId;
		} else {
			flags |= MessageFlag::HasPostAuthor;
		}
		if (!message.postAuthor.empty()) {
			flags |= MessageFlag::HasPostAuthor;
		}

		auto fields = HistoryItemCommonFields{
			.id = history->nextNonHistoryEntryId(),
			.flags = flags,
			.from = from ? from->id : 0,
			.date = date,
			.postAuthor = !message.postAuthor.empty()
				? QString::fromStdString(message.postAuthor)
				: from
					? QString()
					: u"unknown user: %1"_q.arg(message.fromId),
		};
		const auto media = AxMedia::Restore(&history->session(), message);
		if (media.document) {
			return history->makeMessage(std::move(fields),
				not_null<DocumentData*>(media.document), text);
		} else if (media.photo) {
			return history->makeMessage(std::move(fields),
				not_null<PhotoData*>(media.photo), text);
		}
		return history->makeMessage(std::move(fields),
			std::move(text), MTP_messageMediaEmpty());
	};

	const auto addSimpleTextMessage = [&](TextWithEntities &&text)
	{
		addPart(makeSimpleTextMessage(std::move(text)), message.date);
	};

	auto textAndEntities = tr::marked(QString::fromStdString(message.text));
	const auto entities = AxMapper::deserializeTextWithEntities(
		message.textEntities);
	textAndEntities.entities = Api::EntitiesFromMTP(
		&history->session(),
		entities.v);
	addSimpleTextMessage(std::move(textAndEntities));
}

} // namespace MessageHistory
