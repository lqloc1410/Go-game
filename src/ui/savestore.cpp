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
    std::string savesDir() {
        std::error_code ec;
        fs::create_directories("data/saves", ec);
        return "data/saves";
    }
    std::string autosavePath() {
        return "data/autosave.sgf";
    }
    std::string defaultName(int boardSize) {
        std::time_t t = std::time(nullptr);
        std::tm tm = *std::localtime(&t);
        std::ostringstream os;
        os << "go_" << boardSize << "x" << boardSize << "_" << std::put_time(&tm,  "%Y%m%d_%H%M") << ".sgf";
        return os.str();
    }
    std::string fileName(const std::string& path) {
        return fs::path(path).filename().string();
    }
    std::string withExtension(const std::string& path) {
        fs::path p(path);
        if (!p.has_extension()) p += ".sgf";
        return p.string();
    }
    std::vector<info> list() {
        std::vector<info> out;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(savesDir(), ec)) {
            if (!entry.is_regular_file(ec) || entry.path().extension() != ".sgf") continue;
            info in;
            in.path = entry.path().string();
            in.name = entry.path().filename().string();

            auto ft = fs::last_write_time(entry.path(), ec);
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
                in.vsAI = log.get_is_ai();
                in.difficulty = log.get_difficulty_str();
                std::string r = log.get_result_str();
                in.result = (r == "?") ? "" : r;
            }
            out.push_back(std::move(in));
        }
        std::sort(out.begin(), out.end(), [](const info& a, const info& b) { return a.stamp > b.stamp; });
        return out;
    }   
}