#include "tracker.hpp"

#include "rewards.hpp"

#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace tracker {

namespace {

using app::Lock;
using app::Now;

constexpr uint32_t TickMs  = 500;
constexpr uint64_t SaveMs  = 5'000;
constexpr uint64_t RetryMs = 5'000;

// Messages of the plugin channel. Each starts with the numbers in this order.
constexpr uint16_t KillMessage   = 1; // host to client: monster key, difficulty
constexpr uint16_t ClaimMessage  = 2; // client to host: reward hash
constexpr uint16_t ResultMessage = 3; // host to client: reward hash, 1 if given
struct KillData {
	uint32_t monster;
	uint32_t difficulty;
};
struct ResultData {
	uint64_t reward;
	uint64_t given;
};

// UI thread only, except the atomics.
std::filesystem::path File;
bool                  ReadOnly    = false; // the file could not be read, so it is never written
bool                  WasDead     = false;
uint64_t              SavedAt     = 0;
uint64_t              ConnectedAt = 0;
std::atomic_bool      Unsaved     = false;
std::atomic_bool      Connected   = false; // client: the channel to the host is open
std::atomic_bool      IsClient    = false;
std::mutex            FileLock;

D2RL::Network::ChannelHandle             Channel = {};
std::vector<D2RL::Network::PeerHandle>   Peers; // host: behind PeerLock
std::mutex                               PeerLock;

auto ReadFile(const std::filesystem::path& path) -> std::optional<std::string> {
	std::ifstream in(path, std::ios::binary);
	if (!in) return std::nullopt;
	return std::string(std::istreambuf_iterator<char>(in), {});
}

auto SaveFolder(const D2RL::PluginContext* context) -> std::filesystem::path {
	wchar_t  path[1024] {};
	uint32_t size = 0;
	if (!D2RL::HasApi(context->api) || context->api->getStoragePath(context, D2RL::Storage::Kind::SaveFolder, path, static_cast<uint32_t>(std::size(path)), &size) != D2RL::Storage::Result::Success) return {};
	return path;
}

void Load(const D2RL::PluginContext* context, const std::string& name, bool hardcore) {
	const auto folder = SaveFolder(context);
	if (folder.empty()) return;
	const std::scoped_lock file(FileLock);
	File     = folder / std::u8string(name.begin(), name.end());
	File    += L".abs";
	ReadOnly = false;

	kc::Progress loaded;
	std::error_code error;
	if (std::filesystem::exists(File, error)) {
		auto bytes  = ReadFile(File);
		auto parsed = bytes ? kc::save::Decode(*bytes) : std::nullopt;
		if (parsed) {
			loaded = std::move(*parsed);
			// One copy of the file from before this plugin wrote to it.
			auto original = File;
			original += L".original";
			std::filesystem::copy_file(File, original, std::filesystem::copy_options::skip_existing, error);
		} else {
			ReadOnly = true;
			context->LogError(("The kill file of " + name + " is damaged or has a different format. It stays as it is, and nothing is saved.").c_str());
		}
	}
	{
		const std::scoped_lock guard(Lock);
		loaded.Merge(Now.progress);
		Now.progress  = std::move(loaded);
		Now.character = name;
		Now.hardcore  = hardcore;
		Now.message.clear();
	}
	app::Dirty = true;
}

void Unload(const D2RL::PluginContext* context) {
	Save(context);
	const std::scoped_lock guard(Lock);
	Now.progress = {};
	Now.character.clear();
	app::Dirty = true;
}

void SendKill(const D2RL::PluginContext* context, const KillData& kill) {
	if (app::Network == nullptr) return;
	const std::scoped_lock guard(PeerLock);
	for (const auto peer : Peers) (void)app::Network->sendToClient(context, Channel, peer, KillMessage, &kill, sizeof(kill));
}

void __cdecl OnMonsterDeath(const D2RL::PluginContext* context, const D2RL::Lifecycle::MonsterDeathEvent* event, void*) noexcept {
	if (event->difficulty >= kc::DifficultyCount) return;
	uint32_t                  key  = event->monster.classId;
	D2RL::UnitHandle          unit = D2RL::InvalidUnitHandle;
	D2RL::Units::MonsterInfo  info { .structSize = sizeof(D2RL::Units::MonsterInfo) };
	if (app::Units->handleFromIdentity(context, &event->monster, &unit) == D2RL::Units::Result::Success && app::Units->getMonsterInfo(context, unit, &info) == D2RL::Units::Result::Success &&
	    (info.typeFlags & D2RL::Units::MonsterSuperUnique) != 0) {
		key = kc::SuperUniqueBit | info.superUniqueId;
	}
	{
		const std::scoped_lock guard(Lock);
		const auto*            monster = Now.catalog.Find(key);
		if (monster != nullptr && monster->excluded) return;
		Now.progress.Add({ key, static_cast<uint8_t>(event->difficulty), false });
	}
	SendKill(context, { key, event->difficulty });
	Changed();
}

void __cdecl OnGameplay(const D2RL::PluginContext* context, const D2RL::Lifecycle::GameplayEvent* event, void*) noexcept {
	if (event->kind == D2RL::Lifecycle::GameplayEventKind::GameLeft) {
		Connected = false;
		Save(context);
		const std::scoped_lock guard(Lock);
		Now.progress = {};
		Now.character.clear();
		app::Dirty = true;
	}
}

void Tick(const D2RL::PluginContext* context) {
	if (!app::IsInGame()) {
		IsClient = false;
		const bool loaded = [] {
			const std::scoped_lock guard(Lock);
			return !Now.character.empty();
		}();
		if (loaded) Unload(context);
		return;
	}

	constexpr auto           Ok = D2RL::Units::Result::Success;
	D2RL::Units::SessionInfo session { .structSize = sizeof(D2RL::Units::SessionInfo) };
	D2RL::Units::PlayerInfo  player { .structSize = sizeof(D2RL::Units::PlayerInfo) };
	D2RL::Units::UnitInfo    info {};
	D2RL::UnitHandle         unit = D2RL::InvalidUnitHandle;
	info.structSize               = sizeof(info);
	if (app::Units->getSessionInfo(context, &session) != Ok || app::Units->getLocalPlayer(context, &unit) != Ok || app::Units->getPlayerInfo(context, unit, &player) != Ok) return;

	IsClient = session.role == D2RL::Units::SessionRole::MultiplayerClient;
	const std::string name(player.name, strnlen(player.name, sizeof(player.name)));
	const bool        dead = app::Units->getUnitInfo(context, unit, &info) == Ok && (info.flags & D2RL::Units::UnitDeadOrDying) != 0;

	std::string current;
	{
		const std::scoped_lock guard(Lock);
		current = Now.character;
		if (Now.difficulty != static_cast<int>(session.difficulty)) app::Dirty = true;
		Now.difficulty = static_cast<int>(std::min(session.difficulty, 2U));
	}
	if (name.empty() || name.find_first_of("\\/:") != std::string::npos) return;
	if (current != name) {
		if (!current.empty()) Unload(context);
		Load(context, name, (player.flags & D2RL::Units::PlayerHardcore) != 0);
		WasDead = dead;
	}
	if (dead && !WasDead) {
		{
			const std::scoped_lock guard(Lock);
			Now.progress.Add({ 0, static_cast<uint8_t>(Now.difficulty), true });
		}
		Changed();
	}
	WasDead = dead;

	if (IsClient && !Connected && app::Network != nullptr && GetTickCount64() - ConnectedAt > RetryMs) {
		ConnectedAt = GetTickCount64();
		(void)app::Network->connectToHost(context, Channel);
	}
	if (Unsaved && GetTickCount64() - SavedAt > SaveMs) Save(context);
}

void __cdecl OnTick(const D2RL::PluginContext* context, void*) noexcept {
	Tick(context);
	if (app::Threads->runOnUiThreadAfter(context, TickMs, OnTick, nullptr) != D2RL::Threads::Result::Success) context->LogError("The update timer stopped, so deaths are not counted and nothing is saved until the game ends.");
}

// ------------------------------------------------------------ TCP/IP

struct HostClaim {
	D2RL::Network::PeerHandle peer;
	uint64_t                  reward;
};

void __cdecl GiveToPeer(const D2RL::PluginContext* context, void* data) noexcept {
	const std::unique_ptr<HostClaim> claim(static_cast<HostClaim*>(data));
	std::optional<kc::Reward>        reward;
	{
		const std::scoped_lock guard(Lock);
		if (const auto* found = Now.FindReward(claim->reward); found != nullptr) reward = *found;
	}
	D2RL::PlayerHandle player = D2RL::InvalidPlayerHandle;
	const bool         given  = reward && app::Network->getPeerPlayer(context, Channel, claim->peer, &player) == D2RL::Network::Result::Success && rewards::Give(context, player, *reward);
	const ResultData   result { claim->reward, given ? 1ULL : 0ULL };
	(void)app::Network->sendToClient(context, Channel, claim->peer, ResultMessage, &result, sizeof(result));
}

void __cdecl OnHostMessage(const D2RL::PluginContext* context, D2RL::Network::ChannelHandle, D2RL::Network::PeerHandle peer, uint16_t message, const void* data, uint32_t size, void*) noexcept {
	if (message != ClaimMessage || size != sizeof(uint64_t)) return;
	auto claim = std::make_unique<HostClaim>(HostClaim { peer, *static_cast<const uint64_t*>(data) });
	if (app::Threads->runOnGameThread(context, GiveToPeer, claim.get()) == D2RL::Threads::Result::Success) (void)claim.release();
}

void __cdecl OnClientMessage(const D2RL::PluginContext* context, D2RL::Network::ChannelHandle, uint16_t message, const void* data, uint32_t size, void*) noexcept {
	if (!IsClient) return;
	if (message == KillMessage && size == sizeof(KillData)) {
		const auto kill = *static_cast<const KillData*>(data);
		if (kill.difficulty >= kc::DifficultyCount) return;
		{
			const std::scoped_lock guard(Lock);
			Now.progress.Add({ kill.monster, static_cast<uint8_t>(kill.difficulty), false });
		}
		Changed();
	} else if (message == ResultMessage && size == sizeof(ResultData)) {
		const auto result = *static_cast<const ResultData*>(data);
		rewards::Finish(context, result.reward, result.given != 0);
	}
}

void __cdecl OnConnection(const D2RL::PluginContext*, const D2RL::Network::ConnectionEvent* event, void*) noexcept {
	const bool open = event->state == D2RL::Network::ConnectionState::Connected;
	if (IsClient) {
		Connected = open;
		return;
	}
	const std::scoped_lock guard(PeerLock);
	std::erase(Peers, event->peer);
	if (open) Peers.push_back(event->peer);
}

}

auto Start(const D2RL::PluginContext* context, const D2RL::LifecycleService* lifecycle) -> bool {
	const D2RL::Lifecycle::MonsterDeathListener deaths {
		.structSize = D2RL::Lifecycle::MonsterDeathListenerSize,
		.callback   = OnMonsterDeath,
	};
	D2RL::Lifecycle::ListenerHandle handle = D2RL::Lifecycle::InvalidHandle;
	if (lifecycle->registerMonsterDeathListener(context, &deaths, &handle) != D2RL::Lifecycle::Result::Success) return false;

	const D2RL::Lifecycle::GameplayEventListener left {
		.structSize = D2RL::Lifecycle::GameplayEventListenerSize,
		.kind       = D2RL::Lifecycle::GameplayEventKind::GameLeft,
		.callback   = OnGameplay,
	};
	if (lifecycle->registerGameplayEventListener(context, &left, &handle) != D2RL::Lifecycle::Result::Success) return false;

	if (app::Network != nullptr) {
		const D2RL::Network::ChannelRegistration channel {
			.structSize         = D2RL::Network::ChannelRegistrationSize,
			.localChannelId     = 1,
			.compatibilityToken = 0x4B43'0001ULL, // change with the messages above
			.hostMessage        = OnHostMessage,
			.clientMessage      = OnClientMessage,
			.connectionState    = OnConnection,
		};
		if (app::Network->registerChannel(context, &channel, &Channel) != D2RL::Network::Result::Success) {
			context->LogWarn("Could not open the plugin channel, so players who join this game get no kills.");
			app::Network = nullptr;
		}
	}
	return app::Threads->runOnUiThreadAfter(context, TickMs, OnTick, nullptr) == D2RL::Threads::Result::Success;
}

void Changed() {
	Unsaved    = true;
	app::Dirty = true;
}

void Save(const D2RL::PluginContext* context) {
	const std::scoped_lock file(FileLock);
	if (ReadOnly || File.empty()) return;
	std::string bytes;
	{
		const std::scoped_lock guard(Lock);
		if (Now.character.empty() || !Unsaved.exchange(false)) return;
		bytes = kc::save::Encode(Now.progress);
	}
	SavedAt = GetTickCount64();

	auto temporary = File;
	temporary += L".tmp";
	auto backup = File;
	backup += L".bak";
	std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
	out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
	out.close();
	std::error_code error;
	std::filesystem::copy_file(File, backup, std::filesystem::copy_options::overwrite_existing, error);
	if (!out || !MoveFileExW(temporary.c_str(), File.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		Unsaved = true;
		context->LogError("Could not save the kill file.");
	}
}

auto ClaimFromHost(const D2RL::PluginContext* context, uint64_t reward) -> bool {
	if (!IsClient) return false;
	if (app::Network == nullptr || !Connected || app::Network->sendToHost(context, Channel, ClaimMessage, &reward, sizeof(reward)) != D2RL::Network::Result::Success) {
		rewards::Finish(context, reward, false);
	}
	return true;
}

}
