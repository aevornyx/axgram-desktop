// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#include "ax/ax_worker.h"

#include "ax/data/entities.h"
#include "ax/ax_settings.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_user.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "apiwrap.h"

namespace AxWorker {
namespace {

constexpr auto kInterval = crl::time(3000);

std::unordered_map<ID, bool> state;

void RunOnce();

base::Timer &WorkerTimer() {
	static auto timer = base::Timer([] {
		RunOnce();
	});
	return timer;
}

void LateInit() {
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (const auto session = account->maybeSession()) {
			const auto id = session->userId().bare;
			state[id] = true;
		}
	}
}

void RunOnce() {
	if (!Core::IsAppLaunched()
		|| !Core::App().domain().started()
		|| Core::Quitting()) {
		return;
	}

	if (state.empty()) {
		LateInit();
	}

	const auto t = base::unixtime::now();

	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (account) {
			if (const auto session = account->maybeSession()) {
				const auto id = session->userId().bare;
				if (!state.contains(id)) {
					state[id] = true;
				}

				const auto &ghost = AxSettings::ghost(session);
				if (!ghost.sendOfflinePacketAfterOnline()) {
					continue;
				}

				if (state[id] || session->user()->lastseen().isOnline(t)) {
					session->api().request(MTPaccount_UpdateStatus(
						MTP_bool(true)
					)).send();
					state[id] = false;

					DEBUG_LOG(("[AxGram] Sent offline for account with id %1").arg(id));
				}
			}
		}
	}
}

} // namespace

void markAsOnline(not_null<Main::Session*> session) {
	state[session->userId().bare] = true;
	WorkerTimer().cancel();
	WorkerTimer().callEach(kInterval);
}

void initialize() {
	WorkerTimer().callEach(kInterval);
}

} // namespace AxWorker
