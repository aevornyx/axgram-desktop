// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#pragma once

#include "api/api_common.h"
#include "history/history.h"
#include "main/main_session.h"

#include <atomic>

namespace AxForward {
bool isForwarding(const PeerId &id);
void cancelForward(const PeerId &id, const Main::Session &session);
std::pair<QString, QString> stateName(const PeerId &id);

class ForwardState
{
public:
	enum class State
	{
		Preparing,
		Downloading,
		Sending,
		Finished
	};

	explicit ForwardState(int totalChunks)
	: totalChunks(totalChunks) {
	}

	ForwardState(const ForwardState &other)
	: totalChunks(other.totalChunks.load())
	, currentChunk(other.currentChunk.load())
	, totalMessages(other.totalMessages.load())
	, sentMessages(other.sentMessages.load())
	, state(other.state.load())
	, stopRequested(other.stopRequested.load()) {
	}

	void updateBottomBar(const Main::Session &session, const PeerId *peer, const State &st);

	std::atomic<int> totalChunks = 0;
	std::atomic<int> currentChunk = 0;
	std::atomic<int> totalMessages = 0;
	std::atomic<int> sentMessages = 0;

	std::atomic<State> state = State::Preparing;
	std::atomic<bool> stopRequested = false;

};

bool isAxForwardNeeded(const std::vector<not_null<HistoryItem*>> &items);
bool isAxForwardNeeded(not_null<HistoryItem*> item);
bool isFullAxForwardNeeded(not_null<HistoryItem*> item);
void intelligentForward(
	not_null<Main::Session*> session,
	std::vector<Api::SendAction> actions,
	const Data::ResolvedForwardDraft &draft);
void forwardMessages(
	not_null<Main::Session*> session,
	std::vector<Api::SendAction> actions,
	const Data::ResolvedForwardDraft &draft);

} // namespace AxForward
