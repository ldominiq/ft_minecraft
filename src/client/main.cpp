#include "App.hpp"
#include "UDPClient.hpp"
#include <csignal>
#include <filesystem>
#include <iostream>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <climits>
#endif

// The game loads "assets/", "shaders/" and "fonts/" with relative paths.
// When a player double-clicks the executable (Windows Explorer, macOS Finder,
// a Linux file manager...) the "current directory" is NOT always the folder
// of the executable, so those files wouldn't be found.
// Fix: at startup, move the current directory to the executable's folder.
static void chdirToExecutableDir(const char* argv0)
{
	namespace fs = std::filesystem;
	fs::path exe;

#if defined(_WIN32)
	wchar_t buf[MAX_PATH];
	DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
	if (len > 0 && len < MAX_PATH)
		exe = fs::path(std::wstring(buf, len));
#elif defined(__APPLE__)
	char buf[PATH_MAX];
	uint32_t size = sizeof(buf);
	if (_NSGetExecutablePath(buf, &size) == 0)
		exe = fs::path(buf);
#else
	std::error_code ec;
	exe = fs::read_symlink("/proc/self/exe", ec);
#endif
	if (exe.empty() && argv0)
		exe = fs::absolute(argv0);

	// Only switch if the game data actually sits next to the executable
	// (so running from a dev build directory keeps working as before).
	const fs::path dir = exe.parent_path();
	std::error_code ec2;
	if (!dir.empty() && fs::exists(dir / "shaders", ec2)) {
		fs::current_path(dir, ec2);
		if (ec2)
			std::cerr << "[Init] could not chdir to " << dir << ": " << ec2.message() << std::endl;
	}
}

std::atomic<bool>& interrupted() {
	static std::atomic<bool> flag{false};
	return flag;
}

void handle_sigint(int) {
	interrupted().store(true, std::memory_order_relaxed);
}

int main(int argc, char** argv) {
	chdirToExecutableDir(argc > 0 ? argv[0] : nullptr);

	std::signal(SIGINT, handle_sigint);
	App app;
	app.run();

	return 0;
}
