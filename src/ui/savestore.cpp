#include "ui/savestore.hpp"
#include <GameParser.hpp>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace savestore {

namespace {
    const char* kRecentFile = "data/recent.txt";
    std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c));});
        return s;
    }
    std::vector<std::string> readRecents() {
        std::vector<std::string> v;
        std::ifstream in(kRecentFile);
        std::string line;
        while(std::getline(in, line)) if (!line.empty()) v.push_back(line);
        return v;
    }
    info readInfo(const fs::path& p, bool external) {
        // AI-assisted: see AI133
        info in;
        in.path = p.generic_string();
        in.name = p.filename().string();
        in.folder = p.parent_path().filename().string();
        in.external = external;

        std::error_code ec;
        auto ft = fs::last_write_time(p, ec);
        auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ft - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
        std::time_t tt = std::chrono::system_clock::to_time_t(sys);
        std::tm tm = *std::localtime(&tt);
        std::ostringstream when;
        when << std::put_time(&tm, "%Y-%m-%d %H:%M");
        in.when = when.str();
        in.stamp = static_cast<long long>(tt);

        GameLog log;
        if (auto raw = read_file_to_string(in.path); raw && log.parse(*raw)) {
            in.valid = true;
            in.boardSize = log.get_board_size();
            in.moves = static_cast<int>(log.get_move_count());
            in.vsAI  = log.get_is_ai();
            in.difficulty = log.get_difficulty_str();
            std::string r = log.get_result_str();
            in.result = (r == "?") ? "" : r;
        }
        return in;
    }
}  

    std::string savesDir() {
        // AI-assisted: see AI133
        std::error_code ec;
        fs::create_directories("data/saves", ec);
        return "data/saves";
    }
    
    std::string defaultName(int boardSize) {
        // AI-assisted: see AI133
        std::time_t t = std::time(nullptr);
        std::tm tm = *std::localtime(&t);
        std::ostringstream os;
        os << "go_" << boardSize << "x" << boardSize << "_" << std::put_time(&tm,  "%Y%m%d_%H%M") << ".sgf";
        return os.str();
    }

    std::string uniquePath(int boardSize) {
        // AI-assisted: see AI133
        const fs::path dir = savesDir();
        const std::string stem = fs::path(defaultName(boardSize)).stem().string();
        fs::path p = dir / (stem + ".sgf");
        std::error_code ec;
        for (int n = 2; fs::exists(p, ec); n++) {
            p = dir / (stem + "_" + std::to_string(n) + ".sgf");
        };
        return p.generic_string();
    }
    std::string fileName(const std::string& path) {
        return fs::path(path).filename().string();
    }
    std::string withExtension(const std::string& path) {
        fs::path p(path);
        if (!p.has_extension()) p += ".sgf";
        return p.string();
    }

    void addRecent(const std::string& path) {
        // AI-assisted: see AI133
        std::error_code ec;
        const std::string abs = fs::absolute(path, ec).generic_string();
        std::vector<std::string> v = readRecents();
        v.erase(std::remove(v.begin(), v.end(), abs), v.end());
        v.insert(v.begin(), abs);
        if (v.size() > 30) v.resize(30);
        fs::create_directories("data", ec);
        std::ofstream out(kRecentFile);
        for (const std::string& s : v) out << s << "\n";
    }
    std::vector<info> list() {
        // AI-assisted: see AI133
        std::vector<info> out;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(savesDir(), ec)) {
            if (!entry.is_regular_file(ec) || entry.path().extension() != ".sgf") continue;
            out.push_back(readInfo(entry.path(), false));
        }
        for (const std::string& r : readRecents()) {
            std::error_code e2;
            if (!fs::is_regular_file(r, e2)) continue;
            const bool known = std::any_of(out.begin(), out.end(), [&](const info& i) {std::error_code e3; return fs::equivalent(i.path, r, e3); });
            if (!known) out.push_back(readInfo(r, true));
        }
        std::sort(out.begin(), out.end(), [](const info& a, const info& b) { return a.stamp > b.stamp; });
        return out;
    }   
    std::string latestPath() {
        // AI-assisted: see AI133
        for (const info& i : list()) if (i.valid && !i.external) return i.path;
        return "";
    }
}