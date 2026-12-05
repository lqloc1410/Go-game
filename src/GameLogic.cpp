#include "GameLogic.hpp"
// Definitions for Color-State conversion.
std::optional<Color> StatetoColor(State state){
    if (state == State::Black){
        return Color::Black;
    }else if (state == State::White){
        return Color::White;
    }else{
        return std::nullopt;
    }
}
State ColortoState(Color color){
    return color == Color::Black ? State::Black : State::White;
}
Color invertColor(Color color){
    return color == Color::White ? Color::Black : Color::White;
}

Point::Point(int row, int col){
    // AI-assisted: see AI03
    r = row; c = col;
}

Point toPoint(int id, int sz){
    // AI-assisted: see AI11
    Point tmp;
    
    tmp.r = id / sz;
    tmp.c = id % sz;

    return tmp;
}


Hash::Hash(uint64_t high, uint64_t low) {
    h1= high, h2 = low;
}
Hash Hash::random(){
    return Hash{rng(), rng()};
}
Hash& Hash::operator^=(const Hash& rhs){
    h1 ^= rhs.h1;
    h2 ^= rhs.h2;
    return *this;
}
Hash Hash::operator^(const Hash& rhs) const {
    Hash tmp = *this;
    tmp ^= rhs;
    return tmp;
}

const Hash& HashLUT::getHash(int id, Color color){
    return color == Color::Black ? LUT_black[id] : LUT_white[id];
}


// DSU for easy group joining & finding liberties
DSU::Checkpoint DSU::checkpoint() const {
    // AI-assisted: see AI30
    return {op_history.size(), bitset_history.size()};
}

DSU::DSU(int sz){
    // AI-assisted: see AI03
    board_size = sz;
    int total_cells = board_size * board_size;
    for (int i = 0; i < total_cells; ++i){
        parent[i] = i;
        cmp_size[i] = 1;
        next_stone[i] = i;
    }
}

// Standard DSU stuff
const int DSU::get(int16_t u) const{
    // AI-assisted: see AI32, AI95
    // No path compression here to make it easy to roll back to a previous state.
    // Changes time complexity of DSU to O(logn) instead of O(a(n)).
    int limit = board_size * board_size;
    int count = 0;
    while (u != parent[u] && ++count <= limit) u = parent[u];
    return u;
}

bool DSU::join(int16_t u, int16_t v){
    int16_t ru = get(u), rv = get(v);
    if (ru == rv) return false;

    if (cmp_size[ru] < cmp_size[rv]) std::swap(ru, rv);
    
    // AI-assisted: see AI30
    op_history.push_back({
        OpType::Join, ru, rv, 0, 0
    });
    bitset_history.push_back(liberties[ru]);

    parent[rv] = ru;
    cmp_size[ru] += cmp_size[rv];
    liberties[ru] |= liberties[rv];

    /*
        This is an interesting way to group connected stones together.
        Some small cases:
        1. 
        We have sets A -> A and B -> B. After merging through A and B, A -> B -> A.

        2. 
        We have sets A -> B -> C -> A and D -> E -> D. 
        After merging through B and E, we have A -> B -> D -> E -> C -> A   
    */
    // AI-assisted: see AI02
    std::swap(next_stone[ru], next_stone[rv]);
    return true; 
}

// Helper operations for liberties
const int DSU::count_liberty(int16_t u) const{
    int16_t ru = get(u);
    return liberties[ru].count();
}


void DSU::add_liberty(int16_t u, int16_t lib_cell) {
    int16_t ru = get(u);
    // AI-assisted: see AI30, AI33
    if (!liberties[ru].test(lib_cell)){
        op_history.push_back({
            OpType::BitFlip,
            ru,
            lib_cell,
            0,
            0
        });
        liberties[ru].set(lib_cell);
    }
}

void DSU::remove_liberty(int16_t u, int16_t lib_cell) {
    int16_t ru = get(u);
    // AI-assisted: see AI30, AI33
    if (liberties[ru].test(lib_cell)){
        op_history.push_back({
            OpType::BitFlip,
            ru,
            lib_cell,
            0,
            0
        });
        liberties[ru].reset(lib_cell);
    }
}

// Function to clear a connected group containing u
void DSU::clear_group(int u) {
    // AI-assisted: see AI09
    // Traverses the group containing id u to reset DSU node states
    int curr = u;
    int limit = board_size * board_size;
    int count = 0;
    do {
        int next = next_stone[curr];

        // Reset DSU state so this cell can be played on again later
        parent[curr] = curr;
        cmp_size[curr] = 1;
        liberties[curr].reset();
        next_stone[curr] = curr;

        curr = next;
        if (++count > limit) break; // AI-assisted: see AI95
    } while (curr != u);
}

// Function to get a connected group.
const std::vector<int16_t> DSU::get_group(int u) const {
    // AI-assisted: see AI10
    std::vector<int16_t> group_members;
    int limit = board_size * board_size;
    group_members.reserve(std::min<int>(cmp_size[get(u)], limit));

    // Traverses the group containing id u
    int curr = u;
    int count = 0;
    do {
        int next = next_stone[curr];
        group_members.push_back(static_cast<int16_t>(curr));
        curr = next;
        if (++count > limit) break; // AI-assisted: see AI95
    } while (curr != u);

    return group_members;
}

// CAUTION: Only safe to call on an isolated empty cell, 
// or when looping over ALL members of an entire captured group.
// Calling this on a single stone inside an active group will break everything!
void DSU::reset(int16_t u){
    // AI-assisted: see AI10, AI29, AI30
    op_history.push_back({
        OpType::Reset,
        u,
        parent[u],
        cmp_size[u],
        next_stone[u]
    });
    bitset_history.push_back(liberties[u]);

    parent[u] = u;
    cmp_size[u] = 1;
    liberties[u].reset();
    next_stone[u] = u;
}

void DSU::rollback(Checkpoint cp) {
    // AI-assisted: see AI30
    while (op_history.size() > cp.op_idx) {
        OpRecord op = op_history.back();
        op_history.pop_back();
        switch (op.type) {
            case OpType::BitFlip:
                liberties[op.u].flip(op.v);
                break;
            case OpType::Join: {
                int ru = op.u, rv = op.v;
                std::swap(next_stone[ru], next_stone[rv]);
                liberties[ru] = bitset_history.back();
                bitset_history.pop_back();
                cmp_size[ru] -= cmp_size[rv];
                parent[rv] = rv;
                break;
            }
            case OpType::Reset: {
                int u = op.u;
                parent[u] = op.v;
                cmp_size[u] = op.extra1;
                next_stone[u] = op.extra2;
                liberties[u] = bitset_history.back();
                bitset_history.pop_back();
                break;
            }
        }
    }
}

const int16_t DSU::get_single_liberty(int16_t u) const{
    int16_t ru = get(u);
    if (liberties[ru].count() != 1) return -1;
    // AI-assisted: see AI89
    #if defined (__GNUC__)
        return liberties[ru]._Find_first();
    #else
        int16_t pos = -1;
        const auto& bs_view = liberties[ru];
        for (int i = 0; i < board_size*board_size; ++i){
            if (bs_view.test(i)){
                if (pos == -1) pos = i;
                else return -1;
            }
        }
        return pos;
    #endif
}

UndoState::UndoState(MoveType t, Color c){
    type = t;
    color = c;
    id = -1;
}

RedoState::RedoState(int16_t inp_id, Color inp_color, MoveType inp_type){
    // AI-assisted: see AI36
    id = inp_id;
    color = inp_color;
    type = inp_type;
}

int16_t Board::get(Point point) const{
    // AI-assisted: see AI38
    return to_id(point.r, point.c);
}

template <bool CheckDead>
int Board::score_cnt_helper(int16_t id) const{
    // AI-assisted: see AI08, AI126
    if ((board[id] != State::Empty && (!CheckDead || !is_dead[id])) || visited[id]) return 0;

    bool touches_white = false;
    bool touches_black = false;

    st.push_back(id);
    visited[id] = true;
    int area = 1;
    while (!st.empty()){
        int curr_id = st.back();
        st.pop_back();
        int r = curr_id / board_size, c = curr_id % board_size;
        
        for (int i = 0; i < 4; ++i){
            int nr = r + dr[i], nc = c + dc[i];
            if (nr < 0 || nc < 0 || nr >= board_size || nc >= board_size) continue;

            int nid = get(nr, nc);
            if (visited[nid]) continue;

            if (board[nid] == State::Black && (!CheckDead || !is_dead[nid])) touches_black = true;
            else if (board[nid] == State::White && (!CheckDead || !is_dead[nid])) touches_white = true;
            else{
                visited[nid] = true;
                area += 1;
                st.push_back(nid);
            }
        }
    }

    if (touches_black && !touches_white) return -area;
    else if (touches_white && !touches_black) return area;
    else return 0;
}

bool Board::is_suicide(int16_t id, Color color, SmallVec4 &empty, SmallVec4 &friendly, SmallVec4 &opponent){       
    empty.clear();
    friendly.clear();
    opponent.clear();
    
    int r = id / board_size, c = id % board_size;

    int empty_cnt = 0;
    int valid_friendly_cnt = 0;
    int valid_opponent_cnt = 0;

    State my_state = ColortoState(color);
    for (int i = 0; i < 4; ++i){
        int nr = r + dr[i], nc = c + dc[i];

        if (nr < 0 || nr >= board_size) continue;
        if (nc < 0 || nc >= board_size) continue;

        int nid = get(nr, nc);
        

        if (board[nid] == State::Empty){
            empty.push_back(nid);
            empty_cnt++;
            continue;
        }

        // AI-assisted: see AI04
        int root_nid = liberty_tracker.get(nid);
        if (board[nid] == my_state){
            if (std::find(friendly.begin(), friendly.end(), root_nid) == friendly.end()){
                friendly.push_back(root_nid);
                // AI-assisted: see AI26
                if (liberty_tracker.count_liberty(root_nid) > 1) valid_friendly_cnt++;
            } 
        }else{
            if (std::find(opponent.begin(), opponent.end(), root_nid) == opponent.end()){
                opponent.push_back(root_nid);

                if (liberty_tracker.count_liberty(root_nid) == 1) valid_opponent_cnt++;
            } 
        }
    }

    return empty_cnt == 0 && valid_friendly_cnt == 0 && valid_opponent_cnt == 0;
}

bool Board::is_suicide(int16_t id, Color color, SmallVec4 &opponent){       
    opponent.clear();
    
    int r = id / board_size, c = id % board_size;

    int empty_cnt = 0;
    int valid_friendly_cnt = 0;
    int valid_opponent_cnt = 0;

    State my_state = ColortoState(color);

    for (int i = 0; i < 4; ++i){
        int nr = r + dr[i], nc = c + dc[i];

        if (nr < 0 || nr >= board_size) continue;
        if (nc < 0 || nc >= board_size) continue;

        int nid = get(nr, nc);
        

        // AI-assisted: see AI29
        if (board[nid] == State::Empty){
            empty_cnt++;
            continue;
        }
        int root_nid = liberty_tracker.get(nid);
        if (board[nid] == my_state){
            // AI-assisted: see AI26
            if (liberty_tracker.count_liberty(root_nid) > 1) valid_friendly_cnt++;
        }else{
            // AI-assisted: see AI04, AI31
            if (std::find(opponent.begin(), opponent.end(), root_nid) == opponent.end()){
                opponent.push_back(root_nid);
                if (liberty_tracker.count_liberty(root_nid) == 1) valid_opponent_cnt++;
            } 
        }
    }

    return empty_cnt == 0 && valid_friendly_cnt == 0 && valid_opponent_cnt == 0;
}

Board::Board(int sz, double km, int hc){
    // AI-assisted: see AI03, AI68
    if (sz < 2 || sz > MAX_BOARD_WIDTH) throw std::invalid_argument("Board size must be between 2 and MAX_BOARD_WIDTH");
    board_size = sz; 
    komi = km;
    handicap = hc; // AI-assisted: see AI127
    liberty_tracker = DSU(sz);  
    cell_cnt = board_size*board_size;
    seen_hashes.reserve(3 * cell_cnt);
    seen_hashes.push_back(curr_hash);
    // AI-assisted: see AI75, AI95
    get_rand = std::uniform_int_distribution(0, sz * sz - 1);
    st.reserve(cell_cnt);
    std::random_device rd;
    gen.seed(rd());

    empty_cnt = cell_cnt;
    for (int16_t i = 0; i < cell_cnt; ++i) {
        empty_cells[i] = i;
        empty_idx[i] = i;
    }
}

template <bool FastKo>
bool Board::is_legal_impl(int16_t curr_id, Color color)  {
    if (curr_id < 0 || curr_id >= cell_cnt || board[curr_id] != State::Empty) {
        return false;
    }

    Color opp_color = invertColor(color);

    // AI-assisted: see AI27, AI84
    SmallVec4 opponent;

    if (is_suicide(curr_id, color, opponent)) return false;
    
    Hash tmp_hash = curr_hash ^ HashLUT::getHash(curr_id, color);
    for (int opp_root : opponent) {
        if (liberty_tracker.count_liberty(opp_root) == 1) { // Only groups with 1 liberty die!
            std::vector<int16_t> tmp = liberty_tracker.get_group(opp_root);
            for (int16_t id : tmp) {
                tmp_hash ^= HashLUT::getHash(id, opp_color);
            }
        }
    }

    // AI-assisted: see AI128
    if constexpr (FastKo) {
        if (has_seen_hash_fast(tmp_hash)) return false;
    } else {
        if (has_seen_hash(tmp_hash)) return false;
    }

    return true;
}

bool Board::is_legal(int16_t curr_id, Color color) {
    return is_legal_impl<false>(curr_id, color);
}

bool Board::is_legal_fast(int16_t curr_id, Color color) {
    return is_legal_impl<true>(curr_id, color);
}

std::vector<int16_t> Board::get_legal_moves(Color color) {
    // AI-assisted: see AI27
    std::vector<int16_t> ans;
    ans.reserve(cell_cnt);
    for (int i = 0; i < cell_cnt; ++i){
        if (board[i] == State::Empty && is_legal(i, color)){
            ans.push_back(i);
        }
    }

    return ans;
}

bool Board::is_eye(int16_t id, Color color) {
    // AI-assisted: see AI71, AI75, AI94, AI118
    if (id < 0 || id >= cell_cnt || board[id] != State::Empty) return false;
    int r = id / board_size, c = id % board_size;

    State my_state = ColortoState(color);
    State opp_state = ColortoState(invertColor(color));

    int16_t first_root = -1;
    bool same_root = true;

    // Case 1: Check all orthogonal neighbors are friendly and not in 1-liberty atari.
    // Also track whether they all belong to the exact same connected DSU chain.
    for (int i = 0; i < 4; ++i) {
        int nr = r + dr[i], nc = c + dc[i];
        if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;
        int16_t nid = static_cast<int16_t>(nr * board_size + nc);
        if (board[nid] != my_state) return false;
        int16_t root = static_cast<int16_t>(liberty_tracker.get(nid));
        if (first_root == -1) {
            first_root = root;
            if (liberty_tracker.count_liberty(root) <= 1) return false;
        } else if (root != first_root) {
            same_root = false;
            if (liberty_tracker.count_liberty(root) <= 1) return false;
        }
    }

    // Case 2: Single connected chain surrounds `id` -> already connected outside, so opponent
    // diagonal stones can never force a false-eye cut; guaranteed true eye.
    if (same_root && first_root != -1) return true;

    // Case 3: Multiple distinct friendly chains meet at `id` -> check diagonals for a false eye.
    int valid = 0, friendly = 0, opp_diag = 0;
    for (int i = 0; i < 4; ++i) {
        int nr = r + drd[i], nc = c + dcd[i];
        if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;
        valid += 1;
        State s = board[nr * board_size + nc];
        if (s == my_state) friendly += 1;
        else if (s == opp_state) opp_diag += 1;
    }

    // Center (4 diagonals): false eye if >=2 opponent diagonals or 0 friendly diagonals.
    // Edge/corner (<4 diagonals): false eye if >=1 opponent diagonal or 0 friendly diagonals.
    if (valid == 4) {
        return opp_diag <= 1 && friendly >= 1;
    }
    return opp_diag == 0 && friendly >= 1;
}

void Board::getReasonablePts(Color color, std::vector<int16_t> &out) {
    // AI-assisted: see AI82, AI90, AI106
    out.clear();
    int total_stones = black_cnt + white_cnt;
    bool has_stones = total_stones > 0;
    bool allow_strategic_lines = total_stones < (cell_cnt / 3);

    for (int16_t i = 0; i < cell_cnt; ++i) {
        if (board[i] != State::Empty) continue;

        if (has_stones) {
            int r = i / board_size, c = i % board_size;
            bool strategic_line = false;
            if (allow_strategic_lines) {
                int dist_r = std::min(r, board_size - 1 - r);
                int dist_c = std::min(c, board_size - 1 - c);
                int line = std::min(dist_r, dist_c);
                strategic_line = (line == 2 || line == 3);
            }

            if (!strategic_line) {
                bool near_stone = false;
                for (int dr_i = -2; dr_i <= 2 && !near_stone; ++dr_i) {
                    for (int dc_i = -2; dc_i <= 2; ++dc_i) {
                        int nr = r + dr_i, nc = c + dc_i;
                        if (nr >= 0 && nr < board_size && nc >= 0 && nc < board_size) {
                            if (board[nr * board_size + nc] != State::Empty) {
                                near_stone = true;
                                break;
                            }
                        }
                    }
                }
                if (!near_stone) continue;
            }
        }

        if (!is_eye(i, color) && is_legal(i, color)) {
            out.push_back(i);
        }
    }

    // Fallback if all local moves are full/illegal
    if (has_stones && out.empty()) {
        for (int16_t i = 0; i < cell_cnt; ++i) {
            if (board[i] == State::Empty && !is_eye(i, color) && is_legal(i, color)) {
                out.push_back(i);
            }
        }
    }
}

template <bool FastKo>
MoveState Board::place_impl(int16_t curr_id, Color color) {
    if (curr_id < 0 || curr_id >= cell_cnt) {
        return {MoveStatus::OutOfBounds};
    }

    if (board[curr_id] != State::Empty){
        return {MoveStatus::Occupied};
    }

    State my_state = ColortoState(color);
    Color opp_color = invertColor(color);

    // AI-assisted: see AI84
    SmallVec4 friendly, opponent, empty;

    if (is_suicide(curr_id, color, empty, friendly, opponent)) return {MoveStatus::Suicide};
    

    Hash tmp_hash = curr_hash ^ HashLUT::getHash(curr_id, color);
    std::vector<int16_t> captured;

    for (int opp_root : opponent) {
        if (liberty_tracker.count_liberty(opp_root) == 1) { // Only groups with 1 liberty die!
            std::vector<int16_t> tmp = liberty_tracker.get_group(opp_root);
            for (int16_t id : tmp) {
                tmp_hash ^= HashLUT::getHash(id, opp_color);
            }
            captured.insert(captured.end(), tmp.begin(), tmp.end());
        }
    }

    // AI-assisted: see AI128
    if constexpr (FastKo) {
        if (has_seen_hash_fast(tmp_hash)) return MoveState{MoveStatus::Ko};
    } else {
        if (has_seen_hash(tmp_hash)) return MoveState{MoveStatus::Ko};
    }

    if (dead_cnt > 0) clear_dead(); // AI-assisted: see AI126

    // AI-assisted: see AI05, AI30
    MoveState res;
    res.undo_state.emplace();
    res.undo_state -> type = MoveType::Place;
    res.undo_state -> color = color;
    res.undo_state -> id = curr_id;
    res.undo_state -> prev_hash = curr_hash;                // Save PREVIOUS hash
    res.undo_state -> dsu_cp = liberty_tracker.checkpoint();    // Save PREVIOUS DSU

    // AI-assisted: see AI29
    liberty_tracker.reset(curr_id);
    board[curr_id] = my_state;
    remove_empty(curr_id);

    curr_hash = tmp_hash;
    seen_hashes.push_back(curr_hash);

    for (int e : empty) {
        liberty_tracker.add_liberty(curr_id, e);
    }
    for (int f : friendly) {
        liberty_tracker.remove_liberty(f, curr_id);
        liberty_tracker.join(f, curr_id);
    }

    for (int opp_root : opponent) {
        liberty_tracker.remove_liberty(opp_root, curr_id);
    }

    // AI-assisted: see AI03, AI95
    for (int16_t dead_id : captured) {
        liberty_tracker.reset(dead_id);
        board[dead_id] = State::Empty;
        add_empty(dead_id);
        int r = dead_id / board_size, c = dead_id % board_size;
        for (int i = 0; i < 4; ++i) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;

            int nid = get(nr, nc);
            if (board[nid] == my_state) {
                liberty_tracker.add_liberty(nid, dead_id);
            }
        }
    }

    // AI-assisted: see AI08
    if (color == Color::White) {
        white_cnt += 1;
        black_cnt -= static_cast<int>(captured.size());
    } else {
        black_cnt += 1;
        white_cnt -= static_cast<int>(captured.size());
    }

    res.undo_state -> captured = std::move(captured);
    return res;
}

MoveState Board::place(int16_t curr_id, Color color){
    return place_impl<false>(curr_id, color);
}

MoveState Board::place_fast(int16_t curr_id, Color color){
    return place_impl<true>(curr_id, color);
}

MoveState Board::place(Point point, Color color){
    return place(get(point), color);
}

MoveState Board::place_fast(Point point, Color color){
    return place_fast(get(point), color);
}

void Board::undo(const UndoState &state){
    if (state.type != MoveType::Place) return;
    if (dead_cnt > 0) clear_dead(); // AI-assisted: see AI126
    board[state.id] = State::Empty;
    add_empty(state.id);
    State opp_state = ColortoState(invertColor(state.color));
    for (int16_t i: state.captured){
        board[i] = opp_state;
        remove_empty(i);
    }
    // AI-assisted: see AI30
    liberty_tracker.rollback(state.dsu_cp);
    seen_hashes.pop_back();
    curr_hash = state.prev_hash;

    // AI-assisted: see AI08
    if (state.color == Color::Black){
        black_cnt -= 1;
        white_cnt += static_cast<int>(state.captured.size());
    }else{
        white_cnt -= 1;
        black_cnt += static_cast<int>(state.captured.size());
    }
}

double Board::get_komi() const {return komi;}

void Board::display(std::ostream& os) const {
    // AI-assisted: see AI12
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

double Board::calculate_score() const{
    visited.fill(false);

    if (dead_cnt == 0) {
        // AI-assisted: see AI08, AI127
        int score = white_cnt - black_cnt + handicap;
        for (int i = 0; i < cell_cnt; ++i){
            if (board[i] == State::Empty && !visited[i]){
                score += score_cnt_helper<false>(i);
            }
        }
        return static_cast<double>(score) + komi;
    }

    // AI-assisted: see AI126, AI127
    int score = handicap;
    for (int i = 0; i < cell_cnt; ++i){
        if (!is_dead[i] && board[i] != State::Empty){
            score += (board[i] == State::White) ? 1 : -1;
        } else if (!visited[i]){
            score += score_cnt_helper<true>(i);
        }
    }

    return static_cast<double>(score) + komi;
}

struct Region {
    bool active = true;
    std::vector<int16_t> border_roots; // all X-chains touching this region
    std::vector<int16_t> vital_for;    // X-chains adjacent to EVERY empty cell in this region
};

std::bitset<CELL_CNT> Board::get_alive_mask(Color color) const{
    // AI-assisted: see AI126
    std::array<bool, CELL_CNT> visited{};
    std::array<bool, CELL_CNT> in_C{};
    std::queue<int16_t> q;
    std::vector<int16_t> distinct_roots;
    for (int i = 0; i < cell_cnt; ++i){
        int16_t root = get_root(i);
        if (ColortoState(color) == board[i] && !in_C[root]) {
            in_C[root] = true; 
            distinct_roots.push_back(root);
        }
    }

    visited.fill(false);

    const State target = ColortoState(color);
    std::vector<Region> regions;
    std::array<int, CELL_CNT> border_stamp{};
    std::array<int, CELL_CNT> adj_stamp{};
    std::array<int, CELL_CNT> adj_empty_cnt{};
    int region_id = 0;
    int empty_cell_id = 0;

    for (int16_t i = 0; i < cell_cnt; ++i){
        if (board[i] != ColortoState(color) && !visited[i]){
            region_id++;
            Region reg;
            int empty_cnt = 0;

            visited[i] = true;
            q.push(i);
            while (!q.empty()){
                int16_t u = q.front();
                q.pop();

                const bool is_empty = (board[u] == State::Empty);
                if (is_empty){
                    empty_cnt++; empty_cell_id++;
                }

                int r = u / board_size, c = u % board_size;

                for (int d = 0; d < 4; ++d){
                    int nr = r + dr[d], nc = c + dc[d];
                    if (nr < 0 || nr >= board_size || nc < 0 || nc >= board_size) continue;

                    int16_t nid = get(nr, nc);

                    if (board[nid] == target){
                        int16_t root = get_root(nid);

                        if (border_stamp[root] != region_id){
                            border_stamp[root] = region_id;
                            adj_empty_cnt[root] = 0;
                            reg.border_roots.push_back(root);
                        }

                        if (is_empty && adj_stamp[root] != empty_cell_id){
                            adj_stamp[root] = empty_cell_id;
                            adj_empty_cnt[root]++;
                        }
                    } else if (!visited[nid]){
                        visited[nid] = true;
                        q.push(nid);
                    }
                }
            }

            if (empty_cnt > 0) {
                for (int16_t root : reg.border_roots) {
                    if (adj_empty_cnt[root] == empty_cnt) {
                        reg.vital_for.push_back(root);
                    }
                }
            }

            if (!reg.vital_for.empty()) {
                regions.push_back(std::move(reg));
            }
        }
    }

    std::array<int, CELL_CNT> vital_cnt{};
    bool changed = true;
    while (changed) {
        changed = false;

        // 1. Any region bordering a dead/removed X-chain stops being unconditionally enclosed
        for (Region& reg : regions) {
            if (!reg.active) continue;
            for (int16_t b : reg.border_roots) {
                if (!in_C[b]) {
                    reg.active = false;
                    changed = true;
                    break;
                }
            }
        }

        // 2. Count surviving vital regions per active chain
        vital_cnt.fill(0);
        for (const Region& reg : regions) {
            if (!reg.active) continue;
            for (int16_t b : reg.vital_for) {
                if (in_C[b]) vital_cnt[b]++;
            }
        }

        // 3. Chains with fewer than 2 vital regions drop out of C
        for (int16_t b : distinct_roots) {
            if (in_C[b] && vital_cnt[b] < 2) {
                in_C[b] = false;
                changed = true;
            }
        }
    }

    std::bitset<CELL_CNT> alive;
    for (int16_t root : distinct_roots) {
        if (!in_C[root]) continue;
        int16_t curr = root;
        do {
            alive.set(curr);
            curr = get_next_stone(curr);
        } while (curr != root);
    }
    return alive;
}

HistoryTracker::HistoryTracker(int handicap, Color start_turn) {
    handicap_cnt = handicap;
    current_turn = start_turn;
}

EndgameStatus HistoryTracker::is_game_over() const {
    // AI-assisted: see AI36
    int sz = undo_stack.size();
    if (sz == 0) return EndgameStatus::NotOver;
    if (undo_stack.back().type == MoveType::Resign) return EndgameStatus::Resignation;
    if (sz >= 2 && undo_stack[sz - 1].type == MoveType::Pass && undo_stack[sz - 2].type == MoveType::Pass) {
        return EndgameStatus::Pass;
    }
    return EndgameStatus::NotOver;
}

Color HistoryTracker::get_turn() const {
    // AI-assisted: see AI50, AI64
    int total_handicap = static_cast<int>(AddedBlack.size() + undo_stack.size());
    if (total_handicap < handicap_cnt) return Color::Black;
    if (undo_stack.empty() || total_handicap == handicap_cnt) return current_turn;
    return invertColor(undo_stack.back().color);
}

MoveStatus HistoryTracker::play_move(Board &board, int16_t id, Color color){
    // AI-assisted: see AI05
    if (is_game_over() != EndgameStatus::NotOver) return MoveStatus::GameEnded;

    MoveState res = board.place(id, color);

    if (res.status != MoveStatus::Success) return res.status;

    undo_stack.push_back(std::move(*res.undo_state));

    redo_stack.clear();
    return MoveStatus::Success;
}

MoveStatus HistoryTracker::place_setup(Board &board, int16_t id, Color color){
    // AI-assisted: see AI64
    if (is_game_over() != EndgameStatus::NotOver) return MoveStatus::GameEnded;
    if (has_started()) return MoveStatus::InvalidCommand;
    MoveState res = board.place(id, color);

    if (res.status != MoveStatus::Success) return res.status;

    if (color == Color::Black) AddedBlack.push_back(toPoint(id, board.get_size()));
    else AddedWhite.push_back(toPoint(id, board.get_size()));

    return MoveStatus::Success;
}

bool HistoryTracker::undo_move(Board &board){
    if (undo_stack.empty()) return false;
    if (board.has_dead_stones()) board.clear_dead(); // AI-assisted: see AI126

    // AI-assisted: see AI05, AI33
    const UndoState& tmp = undo_stack.back();
    if (tmp.type == MoveType::Place){
        board.undo(undo_stack.back());
    }
    redo_stack.push_back(RedoState(tmp.id, tmp.color, tmp.type));

    undo_stack.pop_back();
    return true;
}

bool HistoryTracker::redo_move(Board &board){
    // AI-assisted: see AI05
    if (redo_stack.empty()) return false;
    if (board.has_dead_stones()) board.clear_dead(); // AI-assisted: see AI126
    
    RedoState tmp = redo_stack.back();

    if (tmp.type == MoveType::Place){
        auto res = board.place(redo_stack.back().id, redo_stack.back().color);
        if (res.status != MoveStatus::Success) return false;
        undo_stack.push_back(std::move(*res.undo_state));
    }else{
        undo_stack.push_back(UndoState(tmp.type, tmp.color));
    }

    redo_stack.pop_back();
    return true;
}

bool HistoryTracker::pass(Color color){
    // AI-assisted: see AI36
    if (is_game_over() != EndgameStatus::NotOver) return false;
    undo_stack.push_back(UndoState(MoveType::Pass, color));
    redo_stack.clear();
    return true;
}

bool HistoryTracker::resign(Color color){
    // AI-assisted: see AI36
    if (is_game_over() != EndgameStatus::NotOver) return false;
    undo_stack.push_back(UndoState(MoveType::Resign, color));
    redo_stack.clear();
    return true;
}

std::optional<Color> HistoryTracker::get_resigned_player() const{
    if (is_game_over() != EndgameStatus::Resignation) return std::nullopt;
    return undo_stack.back().color;
}

const std::vector<UndoState>& HistoryTracker::get_history() const{
    return undo_stack;
}