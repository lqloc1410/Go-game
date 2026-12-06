#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <iostream>
#include <queue>
#include <stdexcept>
#include <vector>

#include "GameLogic.hpp"

/**
 * Minimal reference Go board using BFS flood fill for group/liberty queries
 * and naive full-board history recording for Positional Superko.
 * Intended purely as a differential oracle for Section 6.3 core logic tests.
 */
class BoardReference {
    // AI-assisted: see AI170
public:
    using Grid = std::array<State, CELL_CNT>;

private:
    struct GroupInfo {
        std::vector<int16_t> stones;
        std::bitset<CELL_CNT> liberties;
    };

    int board_size{};
    int cell_cnt{};
    int white_cnt{};
    int black_cnt{};
    double komi = 7.5;
    int handicap = 0;

    Grid board{};
    std::vector<Grid> seen_boards;

    GroupInfo flood_fill(const Grid& g, int16_t start) const {
        GroupInfo info;
        if (start < 0 || start >= cell_cnt) return info;

        const State target = g[start];
        if (target != State::Black && target != State::White) return info;

        std::array<bool, CELL_CNT> visited{};
        std::queue<int16_t> q;
        visited[start] = true;
        q.push(start);

        while (!q.empty()) {
            const int16_t curr = q.front();
            q.pop();
            info.stones.push_back(curr);

            const int r = curr / board_size;
            const int c = curr % board_size;
            for (int i = 0; i < 4; ++i) {
                const int nr = r + dr[i];
                const int nc = c + dc[i];
                if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;

                const int16_t nid = static_cast<int16_t>(nr * board_size + nc);
                if (g[nid] == State::Empty) {
                    info.liberties.set(nid);
                } else if (g[nid] == target && !visited[nid]) {
                    visited[nid] = true;
                    q.push(nid);
                }
            }
        }
        return info;
    }

    bool has_seen_board(const Grid& g) const {
        return std::find(seen_boards.rbegin(), seen_boards.rend(), g) != seen_boards.rend();
    }

    MoveStatus simulate_move(
        int16_t curr_id,
        Color color,
        Grid& next_board,
        std::vector<int16_t>& captured) const
    {
        if (curr_id < 0 || curr_id >= cell_cnt) {
            return MoveStatus::OutOfBounds;
        }
        if (board[curr_id] != State::Empty) {
            return MoveStatus::Occupied;
        }

        const State my_state = ColortoState(color);
        const State opp_state = ColortoState(invertColor(color));

        next_board = board;
        next_board[curr_id] = my_state;
        captured.clear();

        // 1. Capture adjacent opponent groups with 0 remaining liberties
        std::array<bool, CELL_CNT> checked{};
        const int r = curr_id / board_size;
        const int c = curr_id % board_size;
        for (int i = 0; i < 4; ++i) {
            const int nr = r + dr[i];
            const int nc = c + dc[i];
            if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;

            const int16_t nid = static_cast<int16_t>(nr * board_size + nc);
            if (next_board[nid] != opp_state || checked[nid]) continue;

            GroupInfo opp_group = flood_fill(next_board, nid);
            for (int16_t s : opp_group.stones) checked[s] = true;

            if (opp_group.liberties.none()) {
                for (int16_t s : opp_group.stones) {
                    next_board[s] = State::Empty;
                    captured.push_back(s);
                }
            }
        }

        // 2. Capture-before-suicide check
        GroupInfo self_group = flood_fill(next_board, curr_id);
        if (self_group.liberties.none()) {
            return MoveStatus::Suicide;
        }

        // 3. Naive full-board Positional Superko check
        if (has_seen_board(next_board)) {
            return MoveStatus::Ko;
        }

        return MoveStatus::Success;
    }

public:
    explicit BoardReference(int sz = 19, double km = 7.5, int hc = 0)
        : board_size(sz), cell_cnt(sz * sz), komi(km), handicap(hc)
    {
        if (sz < 2 || sz > MAX_BOARD_WIDTH) {
            throw std::invalid_argument("Board size must be between 2 and MAX_BOARD_WIDTH");
        }
        board.fill(State::Empty);
        seen_boards.reserve(3 * cell_cnt);
        seen_boards.push_back(board);
    }

    int16_t get(Point point) const { return to_id(point.r, point.c); }
    inline int16_t get(int r, int c) const { return static_cast<int16_t>(r * board_size + c); }

    inline int16_t to_id(int r, int c) const {
        if (r < 0 || c < 0 || r >= board_size || c >= board_size) return -1;
        return get(r, c);
    }

    bool is_legal(int16_t curr_id, Color color) const {
        Grid next_board;
        std::vector<int16_t> captured;
        return simulate_move(curr_id, color, next_board, captured) == MoveStatus::Success;
    }

    MoveState place(int16_t curr_id, Color color) {
        Grid next_board;
        std::vector<int16_t> captured;
        MoveStatus status = simulate_move(curr_id, color, next_board, captured);
        if (status != MoveStatus::Success) {
            return MoveState{status, std::nullopt};
        }

        MoveState res;
        res.status = MoveStatus::Success;
        res.undo_state.emplace();
        res.undo_state->type = MoveType::Place;
        res.undo_state->color = color;
        res.undo_state->id = curr_id;
        res.undo_state->captured = std::move(captured);

        board = next_board;
        seen_boards.push_back(board);

        const int cap_cnt = static_cast<int>(res.undo_state->captured.size());
        if (color == Color::White) {
            white_cnt += 1;
            black_cnt -= cap_cnt;
        } else {
            black_cnt += 1;
            white_cnt -= cap_cnt;
        }

        return res;
    }

    MoveState place(Point point, Color color) {
        return place(get(point), color);
    }

    void undo(const UndoState& state) {
        if (state.type != MoveType::Place) return;

        board[state.id] = State::Empty;
        const State opp_state = ColortoState(invertColor(state.color));
        for (int16_t id : state.captured) {
            board[id] = opp_state;
        }
        if (seen_boards.size() > 1) {
            seen_boards.pop_back();
        }

        const int cap_cnt = static_cast<int>(state.captured.size());
        if (state.color == Color::Black) {
            black_cnt -= 1;
            white_cnt += cap_cnt;
        } else {
            white_cnt -= 1;
            black_cnt += cap_cnt;
        }
    }

    inline int get_white_cnt() const { return white_cnt; }
    inline int get_black_cnt() const { return black_cnt; }
    inline int get_size() const { return board_size; }
    inline int get_cell_cnt() const { return cell_cnt; }
    inline int get_empty_cnt() const { return cell_cnt - black_cnt - white_cnt; }

    double get_komi() const { return komi; }
    void set_komi(double km) { komi = km; }

    int get_handicap() const { return handicap; }
    void set_handicap(int hc) { handicap = hc; }

    inline State get_cell(int r, int c) const {
        if (static_cast<unsigned>(r) >= static_cast<unsigned>(board_size) ||
            static_cast<unsigned>(c) >= static_cast<unsigned>(board_size)) {
            return State::OutOfBounds;
        }
        return board[get(r, c)];
    }

    inline State get_cell_unchecked(int id) const { return board[id]; }

    inline bool is_empty_cell(int r, int c) const {
        return get_cell(r, c) == State::Empty;
    }

    void display(std::ostream& os = std::cout) const {
        os << "\n    ";
        for (int c = 0; c < board_size; ++c) {
            if (c < 10) os << " " << c << " ";
            else os << c << " ";
        }
        os << "\n";

        for (int r = 0; r < board_size; ++r) {
            if (r < 10) os << " " << r << "  ";
            else os << r << "  ";

            for (int c = 0; c < board_size; ++c) {
                State s = board[get(r, c)];
                char ch = (s == State::Black) ? 'X' : (s == State::White ? 'O' : '.');
                os << " " << ch << " ";
            }

            int go_row = board_size - r;
            os << " " << go_row << "\n";
        }

        os << "    ";
        for (int c = 0; c < board_size; ++c) {
            char col_ch = static_cast<char>((c < 8) ? ('A' + c) : ('A' + c + 1));
            os << " " << col_ch << " ";
        }
        os << "\n";
    }

    int count_lib(int16_t u) const {
        return static_cast<int>(flood_fill(board, u).liberties.count());
    }

    std::bitset<CELL_CNT> get_liberties(int16_t u) const {
        return flood_fill(board, u).liberties;
    }

    int16_t get_only_lib(int16_t u) const {
        std::bitset<CELL_CNT> libs = flood_fill(board, u).liberties;
        if (libs.count() != 1) return -1;
        for (int i = 0; i < cell_cnt; ++i) {
            if (libs.test(i)) return static_cast<int16_t>(i);
        }
        return -1;
    }

    int get_group_size(int16_t u) const {
        return static_cast<int>(flood_fill(board, u).stones.size());
    }

    std::vector<int16_t> get_group(int16_t u) const {
        std::vector<int16_t> stones = flood_fill(board, u).stones;
        std::sort(stones.begin(), stones.end());
        return stones;
    }

    int16_t get_root(int id) const {
        if (id < 0 || id >= cell_cnt) return -1;
        std::vector<int16_t> stones = flood_fill(board, static_cast<int16_t>(id)).stones;
        if (stones.empty()) return static_cast<int16_t>(id);
        return *std::min_element(stones.begin(), stones.end());
    }

    int16_t get_root(int r, int c) const { return get_root(to_id(r, c)); }
    int16_t get_root(Point point) const { return get_root(get(point)); }
};

/**
 * Minimal reference turn/endgame/setup tracker mirroring HistoryTracker
 * for BoardReference differential testing.
 */
class HistoryReference {
private:
    int handicap_cnt = 0;
    Color current_turn = Color::Black;

    std::vector<Point> added_black;
    std::vector<Point> added_white;
    std::vector<UndoState> undo_stack;

public:
    explicit HistoryReference(int handicap = 0, Color start_turn = Color::Black)
        : handicap_cnt(handicap), current_turn(start_turn) {}

    EndgameStatus is_game_over() const {
        const size_t sz = undo_stack.size();
        if (sz == 0) return EndgameStatus::NotOver;
        if (undo_stack.back().type == MoveType::Resign) return EndgameStatus::Resignation;
        if (sz >= 2 && undo_stack[sz - 1].type == MoveType::Pass && undo_stack[sz - 2].type == MoveType::Pass) {
            return EndgameStatus::Pass;
        }
        return EndgameStatus::NotOver;
    }

    bool has_started() const { return !undo_stack.empty(); }

    Color get_turn() const {
        const int total_handicap = static_cast<int>(added_black.size() + undo_stack.size());
        if (total_handicap < handicap_cnt) return Color::Black;
        if (undo_stack.empty() || total_handicap == handicap_cnt) return current_turn;
        return invertColor(undo_stack.back().color);
    }

    MoveStatus play_move(BoardReference& board, int16_t id, Color color) {
        if (is_game_over() != EndgameStatus::NotOver) return MoveStatus::GameEnded;

        MoveState res = board.place(id, color);
        if (res.status != MoveStatus::Success) return res.status;

        undo_stack.push_back(std::move(*res.undo_state));
        return MoveStatus::Success;
    }

    MoveStatus play_move(BoardReference& board, Point p, Color color) {
        return play_move(board, board.get(p), color);
    }

    MoveStatus place_setup(BoardReference& board, int16_t id, Color color) {
        if (is_game_over() != EndgameStatus::NotOver) return MoveStatus::GameEnded;
        if (has_started()) return MoveStatus::InvalidCommand;

        MoveState res = board.place(id, color);
        if (res.status != MoveStatus::Success) return res.status;

        if (color == Color::Black) added_black.push_back(toPoint(id, board.get_size()));
        else added_white.push_back(toPoint(id, board.get_size()));
        return MoveStatus::Success;
    }

    MoveStatus place_setup(BoardReference& board, Point p, Color color) {
        return place_setup(board, board.get(p), color);
    }

    bool undo_move(BoardReference& board) {
        if (undo_stack.empty()) return false;
        const UndoState& top = undo_stack.back();
        if (top.type == MoveType::Place) {
            board.undo(top);
        }
        undo_stack.pop_back();
        return true;
    }

    bool pass(Color color) {
        if (is_game_over() != EndgameStatus::NotOver) return false;
        undo_stack.push_back(UndoState(MoveType::Pass, color));
        return true;
    }

    bool resign(Color color) {
        if (is_game_over() != EndgameStatus::NotOver) return false;
        undo_stack.push_back(UndoState(MoveType::Resign, color));
        return true;
    }
};
