#include "mode/gameSession.hpp"

namespace {
    Difficulty toParserDifficulty(AIDifficulty d) {
        // AI-assisted: see AI121
        switch (d) {
            case AIDifficulty::Easy:   return Difficulty::Easy;
            case AIDifficulty::Medium: return Difficulty::Medium;
            case AIDifficulty::Hard:   return Difficulty::Hard;
        }
        return Difficulty::Hard;
    }

    AIDifficulty toAIDifficulty(Difficulty d) {
        // AI-assisted: see AI121
        switch (d) {
            case Difficulty::Easy:   return AIDifficulty::Easy;
            case Difficulty::Medium: return AIDifficulty::Medium;
            case Difficulty::Hard:   return AIDifficulty::Hard;
        }
        return AIDifficulty::Hard;
    }
}

void GameSession::newGame(int boardSize, float komi, int handicap_cnt) {
    // AI-assisted: see AI59, AI121
    const bool wasAI = game_.get_is_ai();
    const Color prevAIColor = game_.get_ai_color();
    const AIDifficulty prevDiff = ai_.get_difficulty();

    game_ = Game(boardSize, komi, handicap_cnt);
    size_ = game_.get_size();
    handicap = game_.get_history().get_handicap_cnt();
    komi_ = static_cast<float>(game_.get_komi());
    game_.set_ai_config(wasAI, toParserDifficulty(prevDiff), prevAIColor);
    ai_.reset();
}

void GameSession::setAIConfig(bool isAI, AIDifficulty diff, Color aiColor) {
    // AI-assisted: see AI121
    game_.set_ai_config(isAI, toParserDifficulty(diff), aiColor);
    ai_.set_difficulty(diff);
}

MoveType GameSession::lastMoveType() const {
    const auto& hist = game_.get_history().get_history();
    return hist.empty() ? MoveType::DEFAULT : hist.back().type;
}

MoveInfo GameSession::play(int x, int y) {
    // AI-assisted: see AI17, AI59
    if (game_.is_game_over() != EndgameStatus::NotOver) return {MoveStatus::GameEnded};
    if (x < 0 || y < 0 || x >= size_ || y >= size_)      return {MoveStatus::OutOfBounds};
    if (game_.get_cell(y, x) != State::Empty)          return {MoveStatus::Occupied};

    Color me = game_.get_turn();                      // lấy lượt từ logic
    auto oppCount = [&] {
        return me == Color::Black ? game_.get_white_cnt() : game_.get_black_cnt();
    };
    int before = oppCount();

    MoveStatus stat = game_.play_move(y, x);
    if (stat != MoveStatus::Success) return {stat}; 

    int16_t move_id = game_.get_board().to_id(y, x);
    ai_.sync_move(game_.get_board(), move_id, MoveType::Place, me);
    return {stat, before - oppCount(), x, y, false};
}

AISearchInput GameSession::captureAIInput() const {
    // AI-assisted: see AI121
    return { game_.get_board(), game_.get_turn(), lastMoveType() };
}

int16_t GameSession::computeAIMove(const Board& boardCopy, Color aiColor, MoveType lastType) {
    // AI-assisted: see AI121
    // Timer start. Will be commented out after finish testing
    // std::chrono::high_resolution_clock::time_point start_time = std::chrono::high_resolution_clock::now();
    int16_t ans = ai_.choose_move(boardCopy, aiColor, lastType);
    // Timer end. Will be commented out after finish testing
    // std::chrono::high_resolution_clock::time_point end_time = std::chrono::high_resolution_clock::now();
    // std::chrono::duration<double, std::milli> elapsed = end_time - start_time;
    // std::cout  << elapsed.count() << ' ';
    return ans;
}

MoveInfo GameSession::applyAIMove(int16_t move_id) {
    // AI-assisted: see AI121
    if (game_.is_game_over() != EndgameStatus::NotOver) return {MoveStatus::GameEnded};

    Color me = game_.get_turn();
    if (move_id == -1) {
        if (!game_.pass()) return {MoveStatus::GameEnded};
        ai_.sync_move(game_.get_board(), -1, MoveType::Pass, me);
        return {MoveStatus::Success, 0, -1, -1, true};
    }

    auto oppCount = [&] {
        return me == Color::Black ? game_.get_white_cnt() : game_.get_black_cnt();
    };
    int before = oppCount();

    MoveStatus stat = game_.play_move(move_id);
    if (stat != MoveStatus::Success) return {stat};

    ai_.sync_move(game_.get_board(), move_id, MoveType::Place, me);
    Point p = toPoint(move_id, size_);
    return {stat, before - oppCount(), p.c, p.r, false};
}

MoveInfo GameSession::playAIMove() {
    // AI-assisted: see AI103, AI121
    if (game_.is_game_over() != EndgameStatus::NotOver) return {MoveStatus::GameEnded};
    AISearchInput in = captureAIInput();
    return applyAIMove(computeAIMove(in.board, in.color, in.lastMoveType));
}

bool GameSession::pass() {
    // AI-assisted: see AI17, AI103
    Color me = game_.get_turn();
    if (!game_.pass()) return false;
    ai_.sync_move(game_.get_board(), -1, MoveType::Pass, me);
    return true;
}

bool GameSession::undo() {
    // AI-assisted: see AI17, AI103
    if (!game_.undo()) return false;
    ai_.reset();
    return true;
}

bool GameSession::redo() {
    // AI-assisted: see AI17, AI103
    if (!game_.redo()) return false;
    ai_.reset();
    return true;
}

bool GameSession::resign() {
    if (!game_.resign()) return false;
    ai_.reset();
    return true;
}

bool GameSession::finishLoad(bool status) {
    // AI-assisted: see AI59, AI121
    if (!status) return false;
    size_ = game_.get_size();
    komi_ = static_cast<float>(game_.get_komi());
    handicap = game_.get_history().get_handicap_cnt();
    ai_.set_difficulty(toAIDifficulty(game_.get_ai_difficulty()));
    ai_.reset();
    scoreConfirmed_ = false;
    return true;
}

bool GameSession::load(const std::string& path) {
    // AI-assisted: see AI133
    Game candidate = game_;
    if (!candidate.load_from_file(path)) return false;
    game_ = std::move(candidate);
    return finishLoad(true);
}

bool GameSession::load() {
    // AI-assisted: see AI133
Game candidate = game_;
    if (!candidate.load_from_file()) return false;
    game_ = std::move(candidate);
    return finishLoad(true);
}

int GameSession::stoneAt(int x, int y) const {
    State s = game_.get_cell(y, x);
    return s == State::Black ? 1 : (s == State::White ? 2 : 0);
}