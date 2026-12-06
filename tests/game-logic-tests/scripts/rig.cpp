#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "GameLogic.hpp"
#include "GameParser.hpp"

#ifdef USE_REFERENCE
#include "BoardReference.hpp"
using BoardType = BoardReference;
using HistoryType = HistoryReference;
#else
using BoardType = Board;
using HistoryType = HistoryTracker;
#endif

namespace {
// AI-assisted: see AI170

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

bool read_coord(std::istream& in, int& r, int& c) {
    std::string tok;
    if (!(in >> tok)) return false;

    if (tok.size() == 2 &&
        tok[0] >= 'a' && tok[0] <= 'z' &&
        tok[1] >= 'a' && tok[1] <= 'z') {
        c = tok[0] - 'a';
        r = tok[1] - 'a';
        return true;
    }

    try {
        size_t pos = 0;
        r = std::stoi(tok, &pos);
        if (pos != tok.size()) return false;
    } catch (...) {
        return false;
    }
    return static_cast<bool>(in >> c);
}

std::string id_to_sgf(int16_t id, int board_size) {
    const int r = id / board_size;
    const int c = id % board_size;
    return std::string{static_cast<char>('a' + c), static_cast<char>('a' + r)};
}

bool parse_color(const std::string& tok, Color& out) {
    if (tok == "B" || tok == "b") {
        out = Color::Black;
        return true;
    }
    if (tok == "W" || tok == "w") {
        out = Color::White;
        return true;
    }
    return false;
}

const char* status_token(MoveStatus st) {
    switch (st) {
        case MoveStatus::Success:        return "Success";
        case MoveStatus::Suicide:        return "Suicide";
        case MoveStatus::Ko:             return "Ko";
        case MoveStatus::Occupied:       return "Occupied";
        case MoveStatus::OutOfBounds:    return "OutOfBounds";
        case MoveStatus::GameEnded:      return "GameEnded";
        case MoveStatus::InvalidCommand: return "InvalidCommand";
        default:                         return "Unknown";
    }
}

const char* endgame_token(EndgameStatus st) {
    switch (st) {
        case EndgameStatus::NotOver:     return "NotOver";
        case EndgameStatus::Pass:        return "Pass";
        case EndgameStatus::Resignation: return "Resignation";
        default:                         return "Unknown";
    }
}

bool is_occupied(const BoardType& board, int16_t id) {
    if (id < 0 || id >= board.get_cell_cnt()) return false;
    State st = board.get_cell_unchecked(id);
    return st == State::Black || st == State::White;
}

std::vector<int16_t> get_sorted_group(const BoardType& board, int16_t id) {
    if (!is_occupied(board, id)) return {};
#ifdef USE_REFERENCE
    return board.get_group(id);
#else
    std::vector<int16_t> members;
    const int limit = board.get_cell_cnt();
    int16_t curr = id;
    int count = 0;
    do {
        members.push_back(curr);
        curr = board.get_next_stone(curr);
        if (++count > limit) break;
    } while (curr != id);
    std::sort(members.begin(), members.end());
    return members;
#endif
}

bool load_initial_board(const std::string& header, BoardType& out_board, HistoryType& out_history) {
    std::istringstream hs(header);
    std::string first;
    hs >> first;

    if (first == "EMPTY") {
        int sz = 0;
        if (!(hs >> sz)) {
            std::cerr << "Missing board size after EMPTY\n";
            return false;
        }
        int hc = 0;
        if (hs >> hc) {
            if (hc < 0 || hc == 1) {
                std::cerr << "Invalid handicap count after EMPTY: " << hc << "\n";
                return false;
            }
        } else if (!hs.eof()) {
            std::cerr << "Invalid handicap token after EMPTY\n";
            return false;
        }
        out_board = BoardType(sz, 7.5, hc);
        const Color start_turn = (hc >= 2) ? Color::White : Color::Black;
        out_history = HistoryType(hc, start_turn);
        return true;
    }

    auto raw = read_file_to_string(header);
    if (!raw.has_value()) {
        raw = read_file_to_string("tests/game-logic-tests/data/" + header);
    }
    if (!raw.has_value()) {
        std::cerr << "Failed to read SGF file: " << header << "\n";
        return false;
    }

    GameLog log;
    if (!log.parse(*raw)) {
        std::cerr << "Failed to parse SGF file: " << header << "\n";
        return false;
    }

    out_board = BoardType(log.get_board_size(), log.get_komi(), log.get_handicap());
    out_history = HistoryType(log.get_handicap(), log.get_starting_player());
    for (const Point& p : log.get_added_positions_black()) {
        if (out_history.place_setup(out_board, p, Color::Black) != MoveStatus::Success) {
            std::cerr << "Illegal AB setup stone in SGF: " << header << "\n";
            return false;
        }
    }
    for (const Point& p : log.get_added_positions_white()) {
        if (out_history.place_setup(out_board, p, Color::White) != MoveStatus::Success) {
            std::cerr << "Illegal AW setup stone in SGF: " << header << "\n";
            return false;
        }
    }
    for (const Move& m : log.get_moves()) {
        if (m.type == MoveType::Place) {
            if (out_history.play_move(out_board, m.point, m.color) != MoveStatus::Success) {
                std::cerr << "Illegal move in SGF: " << header << "\n";
                return false;
            }
        } else if (m.type == MoveType::Pass) {
            if (!out_history.pass(m.color)) {
                std::cerr << "Illegal pass in SGF: " << header << "\n";
                return false;
            }
        }
    }
    if (log.get_result().reason == ResultType::Resignation && log.get_result().winner.has_value()) {
        if (out_history.is_game_over() == EndgameStatus::NotOver) {
            out_history.resign(invertColor(*log.get_result().winner));
        }
    }
    return true;
}

void print_board_grid(const BoardType& board) {
    const int n = board.get_size();
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            State st = board.get_cell(r, c);
            int val = (st == State::Black) ? 1 : (st == State::White ? 2 : 0);
            if (c > 0) std::cout << ' ';
            std::cout << val;
        }
        std::cout << '\n';
    }
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::string header;
    while (std::getline(std::cin, header)) {
        header = trim(header);
        if (!header.empty()) break;
    }
    if (header.empty()) {
        std::cerr << "Empty input\n";
        return 1;
    }

    int cmd_cnt = 0;
    if (!(std::cin >> cmd_cnt) || cmd_cnt < 0) {
        std::cerr << "Invalid command count\n";
        return 1;
    }

    BoardType board;
    HistoryType history;
    if (!load_initial_board(header, board, history)) {
        return 1;
    }

    MoveStatus final_status = MoveStatus::Success;
    int fail_idx = -1;

    for (int idx = 0; idx < cmd_cnt; ++idx) {
        std::string cmd;
        if (!(std::cin >> cmd)) {
            std::cerr << "Unexpected EOF at command " << idx << "\n";
            return 1;
        }

        if (cmd == "PLACE") {
            int r = 0, c = 0;
            std::string col_tok;
            Color col = Color::Black;
            if (!read_coord(std::cin, r, c) || !(std::cin >> col_tok) || !parse_color(col_tok, col)) {
                std::cerr << "Invalid PLACE arguments at command " << idx << "\n";
                return 1;
            }
            MoveStatus status = history.play_move(board, board.to_id(r, c), col);
            if (status != MoveStatus::Success) {
                final_status = status;
                fail_idx = idx;
                break;
            }
        } else if (cmd == "SETUP") {
            int r = 0, c = 0;
            std::string col_tok;
            Color col = Color::Black;
            if (!read_coord(std::cin, r, c) || !(std::cin >> col_tok) || !parse_color(col_tok, col)) {
                std::cerr << "Invalid SETUP arguments at command " << idx << "\n";
                return 1;
            }
            MoveStatus status = history.place_setup(board, board.to_id(r, c), col);
            if (status != MoveStatus::Success) {
                final_status = status;
                fail_idx = idx;
                break;
            }
        } else if (cmd == "HANDICAP") {
            int r = 0, c = 0;
            if (!read_coord(std::cin, r, c)) {
                std::cerr << "Invalid HANDICAP arguments at command " << idx << "\n";
                return 1;
            }
            MoveStatus status = history.place_setup(board, board.to_id(r, c), Color::Black);
            if (status != MoveStatus::Success) {
                final_status = status;
                fail_idx = idx;
                break;
            }
        } else if (cmd == "PASS") {
            std::string col_tok;
            Color col = Color::Black;
            if (!(std::cin >> col_tok) || !parse_color(col_tok, col)) {
                std::cerr << "Invalid PASS arguments at command " << idx << "\n";
                return 1;
            }
            if (!history.pass(col)) {
                final_status = MoveStatus::GameEnded;
                fail_idx = idx;
                break;
            }
        } else if (cmd == "RESIGN") {
            std::string col_tok;
            Color col = Color::Black;
            if (!(std::cin >> col_tok) || !parse_color(col_tok, col)) {
                std::cerr << "Invalid RESIGN arguments at command " << idx << "\n";
                return 1;
            }
            if (!history.resign(col)) {
                final_status = MoveStatus::GameEnded;
                fail_idx = idx;
                break;
            }
        } else if (cmd == "UNDO") {
            history.undo_move(board);
        } else if (cmd == "LEGAL") {
            int r = 0, c = 0;
            std::string col_tok;
            Color col = Color::Black;
            if (!read_coord(std::cin, r, c) || !(std::cin >> col_tok) || !parse_color(col_tok, col)) {
                std::cerr << "Invalid LEGAL arguments at command " << idx << "\n";
                return 1;
            }
            const bool legal = (history.is_game_over() == EndgameStatus::NotOver) &&
                               board.is_legal(board.to_id(r, c), col);
            std::cout << "LEGAL " << r << ' ' << c << ' ' << col_tok << ' ' << (legal ? 1 : 0) << '\n';
        } else if (cmd == "COUNTS") {
            const int b_cnt = board.get_black_cnt();
            const int w_cnt = board.get_white_cnt();
            std::cout << "COUNTS " << b_cnt << ' ' << w_cnt << ' ' << (b_cnt + w_cnt) << '\n';
        } else if (cmd == "ENDGAME") {
            std::cout << "ENDGAME " << endgame_token(history.is_game_over()) << '\n';
        } else if (cmd == "TURN") {
            std::cout << "TURN " << (history.get_turn() == Color::Black ? 'B' : 'W') << '\n';
        } else if (cmd == "LIB") {
            int r = 0, c = 0;
            if (!read_coord(std::cin, r, c)) {
                std::cerr << "Invalid LIB arguments at command " << idx << "\n";
                return 1;
            }
            const int16_t id = board.to_id(r, c);
            if (!is_occupied(board, id)) {
                std::cout << "LIB " << r << ' ' << c << " 0 -1\n";
            } else {
                std::cout << "LIB " << r << ' ' << c << ' '
                          << board.count_lib(id) << ' ' << board.get_only_lib(id) << '\n';
            }
        } else if (cmd == "GROUP") {
            int r = 0, c = 0;
            if (!read_coord(std::cin, r, c)) {
                std::cerr << "Invalid GROUP arguments at command " << idx << "\n";
                return 1;
            }
            const int16_t id = board.to_id(r, c);
            std::vector<int16_t> grp = get_sorted_group(board, id);
            std::cout << "GROUP " << r << ' ' << c << ' ' << grp.size();
            for (int16_t s : grp) {
                std::cout << ' ' << id_to_sgf(s, board.get_size());
            }
            std::cout << '\n';
        } else if (cmd == "SAME_GROUP") {
            int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
            if (!read_coord(std::cin, r1, c1) || !read_coord(std::cin, r2, c2)) {
                std::cerr << "Invalid SAME_GROUP arguments at command " << idx << "\n";
                return 1;
            }
            const int16_t id1 = board.to_id(r1, c1);
            const int16_t id2 = board.to_id(r2, c2);
            bool same = false;
            if (is_occupied(board, id1) && is_occupied(board, id2)) {
                same = (board.get_root(id1) == board.get_root(id2));
            }
            std::cout << "SAME_GROUP " << r1 << ' ' << c1 << ' '
                      << r2 << ' ' << c2 << ' ' << (same ? 1 : 0) << '\n';
        } else if (cmd == "DISPLAY") {
            board.display(std::cout);
        } else {
            std::cerr << "Unknown command '" << cmd << "' at index " << idx << "\n";
            return 1;
        }
    }

    const int b_cnt = board.get_black_cnt();
    const int w_cnt = board.get_white_cnt();
    std::cout << status_token(final_status) << ' ' << fail_idx << '\n';
    std::cout << "COUNTS " << b_cnt << ' ' << w_cnt << ' ' << (b_cnt + w_cnt) << '\n';
    print_board_grid(board);
    return 0;
}
