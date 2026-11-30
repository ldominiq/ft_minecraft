#include "ServerStatus.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#ifdef __linux__
#include <unistd.h>
#endif

#ifndef FTMC_VERSION
#define FTMC_VERSION "dev"
#endif

ServerStatus::ServerStatus(std::string path)
	: path(std::move(path)),
	  lastWrite(startSteady)
{
	if (enabled())
		std::cout << "[Status] Writing server status to '" << this->path << "'" << std::endl;
}

void ServerStatus::recordTick(float tickMs)
{
	ticksSinceWrite++;
	tickMsSum += tickMs;
	tickMsMax = std::max(tickMsMax, tickMs);
}

int64_t ServerStatus::unixNow()
{
	using namespace std::chrono;
	return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// Resident memory of the server process, in bytes (Linux only, 0 elsewhere).
size_t ServerStatus::currentRSS()
{
#ifdef __linux__
	unsigned long size = 0;
	unsigned long rss  = 0;
	FILE *fp = std::fopen("/proc/self/statm", "r");
	if (!fp)
		return 0;
	if (std::fscanf(fp, "%lu %lu", &size, &rss) != 2)
		rss = 0;
	std::fclose(fp);
	return static_cast<size_t>(rss) * static_cast<size_t>(sysconf(_SC_PAGESIZE));
#else
	return 0;
#endif
}

// Player names come from the network, so they could contain quotes or
// control characters that would break the JSON. Escape them.
std::string ServerStatus::jsonEscape(const std::string &s)
{
	std::string out;
	out.reserve(s.size() + 2);
	for (unsigned char c : s) {
		switch (c) {
			case '"':  out += R"(\")"; break;
			case '\\': out += R"(\\)"; break;
			case '\n': out += "\\n";  break;
			case '\r': out += "\\r";  break;
			case '\t': out += "\\t";  break;
			default:
				if (c < 0x20) {
					// Other control characters: \u00XX
					static constexpr char hex[] = "0123456789abcdef";
					out += "\\u00";
					out += hex[c >> 4];
					out += hex[c & 0xF];
				} else {
					out += static_cast<char>(c);
				}
		}
	}
	return out;
}

void ServerStatus::write(const StatusSnapshot &snap)
{
	if (!enabled())
		return;

	using namespace std::chrono;
	const auto    nowSteady = steady_clock::now();
	const int64_t now       = unixNow();
	const int     nPlayers  = static_cast<int>(snap.players.size());

	// --- Tick statistics since last write ----------------------------------
	const double elapsedSec = duration<double>(nowSteady - lastWrite).count();
	const double tps        = elapsedSec > 0.0 ? ticksSinceWrite / elapsedSec : 0.0;
	const double avgTickMs  = ticksSinceWrite > 0 ? tickMsSum / ticksSinceWrite : 0.0;
	const float  maxTickMs  = tickMsMax;
	ticksSinceWrite = 0;
	tickMsSum       = 0.0;
	tickMsMax       = 0.0f;
	lastWrite       = nowSteady;

	// --- Player history (1 point per minute, keep 24h) ---------------------
	// We keep the *maximum* seen during the minute so short visits still show.
	peakPlayers       = std::max(peakPlayers, nPlayers);
	playersThisMinute = std::max(playersThisMinute, nPlayers);
	if (const int64_t minute = now / 60 * 60; minute != lastHistorySample) {
		history.push_back({minute, playersThisMinute});
		if (history.size() > HISTORY_MAX)
			history.pop_front();
		lastHistorySample = minute;
		playersThisMinute = nPlayers;
	} else if (!history.empty()) {
		history.back().players = playersThisMinute;
	}

	// --- Build JSON ---------------------------------------------------------
	std::ostringstream j;
	j.setf(std::ios::fixed);
	j.precision(1);
	j << "{\n";
	j << "  \"version\": \"" << jsonEscape(FTMC_VERSION) << "\",\n";
	j << "  \"updatedAt\": " << now << ",\n";
	j << "  \"startedAt\": " << duration_cast<seconds>(startWall.time_since_epoch()).count() << ",\n";
	j << "  \"uptimeSec\": " << duration_cast<seconds>(nowSteady - startSteady).count() << ",\n";
	j << "  \"port\": " << snap.port << ",\n";
	j << "  \"seed\": " << snap.seed << ",\n";
	j << "  \"tick\": " << snap.tick << ",\n";
	j << "  \"tps\": " << tps << ",\n";
	j << "  \"tickMsAvg\": " << avgTickMs << ",\n";
	j << "  \"tickMsMax\": " << maxTickMs << ",\n";
	j << "  \"memoryMB\": " << (currentRSS() / (1024.0 * 1024.0)) << ",\n";
	j << "  \"isNight\": " << (snap.isNight ? "true" : "false") << ",\n";
	j << "  \"loadedChunks\": " << snap.loadedChunks << ",\n";
	j << "  \"mobs\": { \"zombies\": " << snap.zombies << ", \"creepers\": " << snap.creepers << " },\n";
	j << "  \"itemEntities\": " << snap.itemEntities << ",\n";
	j << "  \"maxPlayers\": " << snap.maxPlayers << ",\n";
	j << "  \"peakPlayers\": " << peakPlayers << ",\n";
	j << "  \"players\": [";
	for (size_t i = 0; i < snap.players.size(); ++i) {
		const auto &p = snap.players[i];
		j << (i ? "," : "") << "\n    { \"name\": \"" << jsonEscape(p.name) << "\", \"pingMs\": " << p.pingMs
		  << ", \"x\": " << p.x << ", \"y\": " << p.y << ", \"z\": " << p.z << " }";
	}
	j << (snap.players.empty() ? "" : "\n  ") << "],\n";
	j << "  \"history\": [";
	for (size_t i = 0; i < history.size(); ++i)
		j << (i ? "," : "") << "[" << history[i].t << "," << history[i].players << "]";
	j << "]\n}\n";

	// --- Atomic write: tmp file + rename -----------------------------------
	const std::string tmp = path + ".tmp";
	{
		std::ofstream f(tmp, std::ios::trunc);
		if (!f) {
			std::cerr << "[Status] cannot open '" << tmp << "' for writing\n";
			return;
		}
		f << j.str();
	}
	std::error_code ec;
	std::filesystem::rename(tmp, path, ec);
	if (ec)
		std::cerr << "[Status] rename failed: " << ec.message() << "\n";
}
