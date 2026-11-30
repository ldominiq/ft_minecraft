#ifndef SERVER_STATUS_HPP
#define SERVER_STATUS_HPP

// ---------------------------------------------------------------------------
// ServerStatus
//
// Writes a small JSON file ("status.json") every few seconds describing the
// state of the server: connected players, tick performance, mobs, chunks...
//
// The website (web/index.html) simply downloads this file with fetch() and
// displays it. We don't need any HTTP code inside the game server: a normal
// web server (nginx) serves the file like any other static file.
//
// Why a file and not a socket/HTTP API?
//   - zero extra dependencies, works the same on Linux / Windows / macOS
//   - if the game server crashes, the file simply stops being updated and the
//     website detects it by looking at the "updatedAt" timestamp.
// ---------------------------------------------------------------------------

#include <chrono>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

struct StatusPlayer {
	std::string name;
	float       pingMs;
	int         x;
	int         y;
	int         z;
};

// Everything the Server knows and wants to publish at a given moment.
// Server fills this struct, ServerStatus turns it into JSON.
struct StatusSnapshot {
	std::vector<StatusPlayer> players;
	int     maxPlayers   = 0;
	int     port         = 0;
	int     seed         = 0;
	int     zombies      = 0;
	int     creepers     = 0;
	int     itemEntities = 0;
	size_t  loadedChunks = 0;
	bool    isNight      = false;
	int32_t tick         = 0;
};

class ServerStatus {
public:
	// `path` is where status.json is written. Empty path = feature disabled.
	explicit ServerStatus(std::string path);

	// Call once per server tick with how long the tick logic took (ms).
	// Used to compute the average tick time and the real TPS.
	void recordTick(float tickMs);

	// Serialises the snapshot to JSON and writes it to disk (atomically:
	// we write "status.json.tmp" then rename it, so the website never reads
	// a half-written file).
	void write(const StatusSnapshot &snap);

	bool enabled() const { return !path.empty(); }

private:
	std::string path;
	std::chrono::system_clock::time_point startWall   = std::chrono::system_clock::now(); // real date/time (for the website)
	std::chrono::steady_clock::time_point startSteady = std::chrono::steady_clock::now(); // monotonic (for uptime/TPS)

	// Tick stats accumulated between two write() calls
	int    ticksSinceWrite   = 0;
	double tickMsSum         = 0.0;
	float  tickMsMax         = 0.0f;
	std::chrono::steady_clock::time_point lastWrite;

	// Player-count history: one sample per minute, last 24h.
	struct HistoryPoint { int64_t t; int players; };
	std::deque<HistoryPoint> history;
	int64_t lastHistorySample = 0;
	int     peakPlayers       = 0;
	int     playersThisMinute = 0; // max seen during the current minute

	static constexpr size_t HISTORY_MAX = 24 * 60;

	static std::string jsonEscape(const std::string &s);
	static int64_t     unixNow();
	static size_t      currentRSS();
};

#endif
