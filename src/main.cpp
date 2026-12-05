#include <SFML/Graphics.hpp>
#include <SFML/Window/ContextSettings.hpp>
#include <iomanip>
#include <sstream>
#include <thread>
#include <algorithm> // AI-assisted: see AI79
#include <cmath>
#include <chrono>
#include <future>
#include "mode/gameSession.hpp"
#include "ui/board.hpp"
#include "ui/hudView.hpp"
#include "ui/fonts.hpp"
#include "ui/layout.hpp"
#include "ui/audio.hpp"
#include "ui/menu.hpp"
#include "ui/render.hpp"
#include "ui/theme.hpp"
#include "ui/filedialog.hpp"
#include "ui/savestore.hpp"
#include "ui/savedview.hpp"
#include "ui/prefs.hpp"
#include "ui/settingsview.hpp"

static std::string marginText(double s) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(1) << (s > 0 ? s : -s);
    return std::string(s > 0 ? "White" : "Black") + " leads by " + os.str();
}
static sf::Sprite coverSprite(const sf::Texture& tex, float W, float H) {
    sf::Sprite s(tex);
    float k = std::max(W / tex.getSize().x, H / tex.getSize().y);
    s.setScale(k, k);
    s.setPosition((W - tex.getSize().x * k) / 2.f, (H - tex.getSize().y * k) / 2.f);
    return s;
}
static sf::ConvexShape roundedRect(sf::Vector2f size, float radius, int pts = 10) {
    // AI-assisted: see AI138
    sf::ConvexShape shape(4 * pts);
    const float pi = 3.14159265f;
    const sf::Vector2f centers[4] = {{size.x - radius, radius}, {size.x - radius, size.y - radius},
                                     {radius, size.y - radius}, {radius, radius}};
    const float start[4] = {-90.f, 0.f, 90.f, 180.f};              // one quarter circle per corner
    int idx = 0;
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < pts; ++i) {
            float a = (start[k] + 90.f * i / (pts - 1)) * pi / 180.f;
            shape.setPoint(idx++, {centers[k].x + radius * std::cos(a), centers[k].y + radius * std::sin(a)});
        }
    return shape;
}

static std::string pointsText(double s) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(1) << (s > 0 ? s : -s);
    return os.str();
}
int main() {
    // AI-assisted: see AI148
    sf::ContextSettings settings;
    settings.antialiasingLevel = 8; // 4 or 8 (driver clamps to max supported)
    sf::RenderWindow window(sf::VideoMode(1150, 800), "Go UI - dev", sf::Style::Default, settings);
    window.setFramerateLimit(60);
    //window.setVerticalSyncEnabled(true);
    window.setView(makeLetterboxView(window.getSize())); // AI-assisted: see AI23


    GameSession game(9);
    BoardView board(9, 800.f);


    Fonts fonts;
    if (!fonts.load()) return 1;
    hudView hud(fonts);

    sf::RectangleShape dim({1150.f, 800.f});
    dim.setFillColor(sf::Color(0, 0, 0, 75));

    std::string currentSavePath;
    bool hasSaveFile = !savestore::latestPath().empty();
    savedView saved(fonts);

    // AI-assisted: see AI49
    enum class screen { Menu, Game, GameOver, Settings, Saved, Placeholder}; //Placeholder is temporary for Saved game and Settings
    screen screen = screen::Menu;
    std::string placeholderTitle;
    bool gameStarted = false;
    Phase prevPhase = game.phase();
    gameCfg cfg;
    menuView menu(fonts, cfg);

    Audio audio;
    
    auto stoneAt = [&](int x, int y) { return game.stoneAt(x, y); };

    button resumeBtn("Resume play", {975.f, 400.f}, {260.f, 46.f}, fonts.body);
    button doneBtn("Done", {975.f, 465.f}, {260.f, 46.f}, fonts.body);
    
    button goNewBtn ("New Game", {575.f, 440.f}, {300.f, 54.f}, fonts.body);
    button goViewBtn ("View board", {575.f, 510.f}, {300.f, 54.f}, fonts.body);
    button goMenuBtn ("Main menu", {575.f, 580.f}, {300.f, 54.f}, fonts.body);

    themeManager& themes = themeManager::instance();
    themes.loadChoice();

    sf::RectangleShape overlay({1150.f, 800.f});
    overlay.setFillColor(sf::Color(0, 0, 0, 170));
    
    const theme& th = themeManager::instance().current();

    sf::ConvexShape box = roundedRect({520.f, 460.f}, 24.f);
    box.setPosition(575.f - 260.f, 400.f - 230.f); 
    box.setOutlineThickness(3.f);

    sf::RectangleShape divider({440.f, 2.f});
    divider.setOrigin(220.f, 1.f);
    divider.setPosition(575.f, 395.f);
    
    bool over = false;
    bool viewingFinalBoard = false;
    // AI-assisted: see AI149
    bool isAI = false;
    std::future<int16_t> aiFuture;
    bool aiThinking = false;
    int aiPlayer = 2; // 1 = Black, 2 = White

    auto waitForAI = [&]{
        if (aiThinking && aiFuture.valid()) { aiFuture.wait(); aiThinking = false; }
    };

    auto isAITurn = [&]{
        return isAI && game.phase() == Phase::Playing && game.currentPlayer() == aiPlayer;
    };

    auto isDead = [&](int x, int y) {
        return game.isDeadStone(x, y);
    };

    auto toAIDiff = [](Difficulty d) {
        // AI-assisted: see AI156
        switch (d) {
            case Difficulty::Easy:   return AIDifficulty::Easy;
            case Difficulty::Medium: return AIDifficulty::Medium;
            case Difficulty::Hard:   return AIDifficulty::Hard;
        }
        return AIDifficulty::Easy;
    };

    auto syncAIFromGame = [&] {
        // AI-assisted: see AI149
        isAI = game.isAI();
        aiPlayer = (game.aiColor() == Color::Black) ? 1 : 2;
    };

    auto performUndo = [&] {
        // AI-assisted: see AI149
        if (!game.undo()) {
            hud.push("Nothing to undo!");
            return;
        }
        if (isAI && isAITurn()) {
            // Undo the preceding human move too so Undo doesn't immediately re-trigger AI.
            // If only the AI's opening move existed, restore it rather than forcing a re-search.
            if (!game.undo()) {
                game.redo();
                hud.push("Nothing to undo!");
            }
        }
    };

    auto performRedo = [&] {
        // AI-assisted: see AI149
        if (!game.redo()) {
            hud.push("Nothing to redo!");
            return;
        }
        if (isAI && isAITurn()) {
            game.redo();
        }
    };

    auto saveGame = [&](bool saveAs, bool quiet) -> bool {
        // AI-assisted: see AI174, AI176
        if (!gameStarted) { 
            if (!quiet) hud.push("Nothing to save yet."); 
            return false; 
        }
        std::string path = currentSavePath;
        if (saveAs) {
            if (fileDialogAvailable()) {
                auto picked = pickSaveFile(reinterpret_cast<void*>(window.getSystemHandle()),
                                        savestore::savesDir(), savestore::defaultName(game.size()));
                if (!picked) return false;                    // cancelled
                path = *picked;
            } 
            else {
                path = savestore::uniquePath(game.size());
            }
        }
        else if (path.empty()) {
            path = savestore::uniquePath(game.size());
        }
        path = savestore::withExtension(path);
        if (!game.save(path)) { 
            if (!quiet) hud.push("Save failed! Try again.");
            return false; 
        }
        currentSavePath = path;
        savestore::addRecent(path);
        hasSaveFile = true;
        if (!quiet) hud.push("Saved " + savestore::fileName(path));
        return true;
    }; 
    auto autosave = [&] {
        // AI-assisted: see AI174, AI176
        if (gameStarted && !game.isGameOver() && game.get_move_cnt() > 0) saveGame(false, true);
    };   

    auto startNewGame = [&] {
        // AI-assisted: see AI138, AI149, AI163
        waitForAI();
        autosave();
        currentSavePath.clear(); //new game get new file
        game.newGame(cfg.boardSize, cfg.komi, cfg.handicap); //mchau nho implement handicaps nhe :3
        game.setAIConfig(cfg.mode == gameMode::PvAI, toAIDiff(cfg.difficulty), Color::White);
        syncAIFromGame();
        board.setBoardSize(cfg.boardSize);
        board.setHover(std::nullopt);
        viewingFinalBoard = false;
        over = false;
        gameStarted = true;
        screen = screen::Game;
        prevPhase = game.phase();
        board.resetAnimation();
    };

    auto loadGame = [&](const std::string& path) -> bool {
        // AI-assisted: see AI174
        waitForAI();                                    // the AI thread must not finish on the old position
        if (!game.load(path)) { hud.push("Could not load " + savestore::fileName(path)); return false; }
        board.setBoardSize(game.size());                // new size + clears the capture animations
        board.setHover(std::nullopt);
        board.resetAnimation();
        viewingFinalBoard = false;
        over = game.isGameOver();
        prevPhase = game.phase();
        gameStarted = true;
        syncAIFromGame();                               // PvP or vs AI (and the AI's color) come from the file
        currentSavePath = path;
        savestore::addRecent(path);
        screen = screen::Game;
        hud.push("Loaded " + savestore::fileName(path));
        return true;
    };

    auto loadFromDialog = [&] {
        // AI-assisted: see AI174
        waitForAI();
        if (!fileDialogAvailable()) { saved.refresh(); screen = screen::Saved; return; }   // no native dialog: use the list
        if (auto picked = pickOpenFile(reinterpret_cast<void*>(window.getSystemHandle()), savestore::savesDir()))
            loadGame(*picked);
    };

    auto checkEnd = [&] {
        

        EndgameStatus now = game.endgameStatus();
    if (now == EndgameStatus::NotOver) {
        over = false;
    }
        if (over) return;
        if (now == EndgameStatus::Pass) {
            double s = game.score();
            std::ostringstream os;
            os << std::fixed << std::setprecision(1) << (s > 0 ? s : -s);
            hud.push(std::string(s > 0 ? "White" : "Black") + " wins by " + os.str() + " points", 8.f);
        }
        else if (now == EndgameStatus::Resignation){
            // AI-assisted: see AI73
            auto tmp = game.resignedPlayer();
            if (!tmp) return;
            
            Color resigned_player = *tmp;
            std::ostringstream os;
            os << (resigned_player == Color::Black ? "White" : "Black");
            os << " wins by resignation.";
            hud.push(os.str());
        }
        else return;
        over = true;
    };

    sf::Clock clock;

    auto makeHudStates = [&] {
        // AI-assisted: see AI147, AI149
        const bool playing = (game.phase() == Phase::Playing);
        return hudButtonStates{
            playing && !aiThinking && !isAITurn(),      // canPass
            playing && !aiThinking,                     // canResign
            playing && !aiThinking,                     // canUndo
            playing && !aiThinking,                     // canRedo
            gameStarted && !aiThinking,                 // canSave
            !aiThinking,                                // canLoad
            gameStarted && !aiThinking,                 // canReset
            true                                        // canMenu
        };
    };
    
    // AI-assisted: see AI151, AI178
    userPrefs prefs;
    prefs.load(); //default = zen

    cfg.theme  = static_cast<boardTheme>(static_cast<int>(themes.currentId()));
    cfg.stones = loadStoneStyle();
    settingsView settingsUi(fonts, cfg, prefs); 

    auto applySettings = [&] {                                               
        themes.set(static_cast<themeID>(static_cast<int>(cfg.theme)));      
        board.setStoneStyle(cfg.stones);                                 
        board.setBoardLook(static_cast<themeID>(prefs.boardLook));       
        audio.apply(prefs.audio);                                
    };
    auto persistSettings = [&] {// writes files: only on Back and on exit
        saveStoneStyle(cfg.stones);
        themes.saveChoice();
        prefs.save();
    };
    applySettings();
    
    //MAIN LOOP!!!
    while (window.isOpen()) {
        sf::Event e;
        while (window.pollEvent(e)) {
            if (e.type == sf::Event::Resized) {
                // AI-assisted: see AI23
                window.setView(makeLetterboxView({e.size.width, e.size.height}));
            }

            if (e.type == sf::Event::Closed) {
                waitForAI();
                persistSettings();
                window.close();
            }

            sf::Vector2f mouse = window.mapPixelToCoords(sf::Mouse::getPosition(window));

            // AI-assisted: see AI49, AI52
            if (screen == screen::Menu) {
                menu.handleEvent(e, mouse);
                switch (menu.takeAction()) {
                    case menuAction::newGame:
                        startNewGame();
                        break;
                    case menuAction::resume:
                        if (gameStarted)
                            screen = screen::Game;
                        else {
                            const std::string latest = savestore::latestPath();
                            if (latest.empty() || !loadGame(latest)) screen = screen::Menu;
                        }
                        /*else {
                            waitForAI();
                            if (game.load()) {
                                screen = screen::Game;
                                board.setBoardSize(game.size());
                                gameStarted = true;
                                over = game.isGameOver();
                                prevPhase = game.phase();
                                board.setHover(std::nullopt);
                                syncAIFromGame();
                            }
                            else screen = screen::Menu;
                        }*/
                        break;
                    case menuAction::openSaved: 
                        saved.refresh();
                        screen = screen::Saved;
                        break;
                    case menuAction::Settings:
                        settingsUi.refresh();
                        screen = screen::Settings;
                        break;
                    case menuAction::exitGame:
                        // AI-assisted: see AI168
                        waitForAI();
                        persistSettings();
                        window.close();
                        break;
                    case menuAction::None:
                        break;
                }
                continue;
            }

            if (screen == screen::Settings) {
                // AI-assisted: see AI178
                settingsUi.handleEvent(e, mouse);
                if (settingsUi.takeChanged()) applySettings();
                switch (settingsUi.takePreview()) {
                    case settingsView::preview::Place:
                        audio.playStone();   
                        break;
                    case settingsView::preview::Capture: 
                        audio.playCapture(); 
                        break;
                    case settingsView::preview::Error:   
                        audio.playError();      
                        break;
                    case settingsView::preview::Score:   
                        audio.playScore();   
                        break;
                    case settingsView::preview::None:    
                        break;
                }
                if (settingsUi.takeBack()) { 
                    persistSettings(); 
                    screen = screen::Menu; 
                }
                continue;
            }

            if (screen == screen::Saved) {
            // AI-assisted: see AI174
            switch (saved.handleEvent(e, mouse)) {
                case savedAction::Load:
                    if (!loadGame(saved.chosenPath())) saved.setNotice("Could not load that file");
                    break;
                case savedAction::Browse: 
                    loadFromDialog();
                    break;
                case savedAction::Back: 
                    screen = screen::Menu;
                    break;
                case savedAction::None: break;
            }
            continue;
            }

            if (screen == screen::Placeholder) {
                if (e.type == sf::Event::KeyPressed && e.key.code == sf::Keyboard::Escape) screen = screen::Menu;
                continue;
            }

            if (e.type == sf::Event::MouseMoved)
                board.setHover((game.phase() == Phase::Playing && !aiThinking && !isAITurn()) ? board.pixelToGrid(mouse) : std::nullopt);

            if (screen == screen::GameOver) {
                // AI-assisted: see AI138
                if (e.type == sf::Event::MouseButtonPressed && e.mouseButton.button == sf::Mouse::Left) {
                    if (goNewBtn.contains(mouse)) {
                        viewingFinalBoard = false;
                        startNewGame();
                    } 
                    else if (goViewBtn.contains(mouse)) {
                        viewingFinalBoard = true;
                        screen = screen::Game;   
                    }
                    else if (goMenuBtn.contains(mouse)) {
                        viewingFinalBoard = false;
                        screen = screen::Menu;
                    }
                }
                if (e.type == sf::Event::KeyPressed && e.key.code == sf::Keyboard::Escape) {
                    viewingFinalBoard = false;
                    screen = screen::Menu;
                }
                continue;
            }


            if (e.type == sf::Event::MouseButtonPressed && e.mouseButton.button == sf::Mouse::Left) {
                bool clickedBoardOrMarking = false;
                switch (game.phase()) {
                    case Phase::Marking:
                        // AI-assisted: see AI133, AI134
                        if (doneBtn.contains(mouse)) {
                            game.confirmScore();
                            clickedBoardOrMarking = true;
                        }
                        else if (resumeBtn.contains(mouse)) {
                            game.resumePlay();
                            hud.push("Back to play");
                            clickedBoardOrMarking = true;
                        }
                        else if (auto p = board.pixelToGrid(mouse)) {
                            game.toggleDeadGroup(p -> x, p -> y);
                            clickedBoardOrMarking = true;
                        }
                        break;
                    case Phase::Playing:
                        if (aiThinking || isAITurn()) break;
                        if (auto p = board.pixelToGrid(mouse)) {
                            clickedBoardOrMarking = true;
                            MoveInfo m = game.play(p->x, p->y);
                            switch (m.result) {
                                case MoveStatus::Success:
                                    if (m.captured > 0) {
                                        hud.push("Captured " + std::to_string(m.captured) + " stones!");
                                        audio.playCapture();
                                    }
                                    else audio.playStone();                            
                                    break;
                                case MoveStatus::Occupied: 
                                    hud.push("That point is already occupied!");
                                    audio.playError(); 
                                    break;
                                case MoveStatus::Ko:  
                                    hud.push("Ko/Superko violation!");
                                    audio.playError(); 
                                    break;
                                case MoveStatus::Suicide:  
                                    hud.push("Suicide is not allowed!");
                                    audio.playError(); 
                                    break;
                                case MoveStatus::GameEnded: 
                                    hud.push("The game is over!"); 
                                    audio.playError();
                                    break;
                                case MoveStatus::OutOfBounds:  
                                    hud.push("Out of bounds!");
                                    audio.playError(); 
                                    break;
                                case MoveStatus::InvalidCommand:  
                                    hud.push("Unknown command. Try again!");
                                    audio.playError(); 
                                    break;
                                default: break;
                                }
                            }
                            break;
                        case Phase::Finished: 
                            break;
                }
                if (!clickedBoardOrMarking) {
                    // AI-assisted: see AI147
                    hudAction act = hud.handleClick(mouse, 800.f, makeHudStates());
                    switch (act) {
                        case hudAction::Pass:
                            if (game.phase() == Phase::Playing) {
                                int who = game.currentPlayer();
                                if (game.pass()) hud.push(who == 1 ? "Black passed." : "White passed.");
                            }
                            break;
                        case hudAction::Resign:
                            if (!game.resign()) hud.push("The game is already over!");
                            break;
                        case hudAction::Undo:
                            if (game.phase() == Phase::Playing && !aiThinking) performUndo();
                            break;
                        case hudAction::Redo:
                            if (game.phase() == Phase::Playing && !aiThinking) performRedo();
                            break;
                        case hudAction::Save:
                            saveGame(false, false);
                            break;
                        case hudAction::SaveAs:
                            saveGame(true, false); // AI-assisted: see AI176
                            break;
                            // mchau pls add this when you have time    

                            //hud.push("Load not implemented yet.");
                            /*if (game.load()) {
                                board.setBoardSize(game.size());
                                board.setHover(std::nullopt);
                                board.resetAnimation();
                                viewingFinalBoard = false;
                                over = game.isGameOver();
                                prevPhase = game.phase();
                                gameStarted = true;
                                syncAIFromGame();
                                hud.push("Game loaded!");
                            }
                            else {
                                hud.push("Load failed! No valid save found.");
                            }*/

                        case hudAction::Reset:
                            waitForAI();
                            autosave();
                            board.resetAnimation();
                            currentSavePath.clear(); // AI-assisted: see AI163
                            game.newGame();
                            viewingFinalBoard = false;
                            over = false;
                            prevPhase = game.phase();
                            hud.push("Board reset!");
                            break;
                        case hudAction::Menu:
                            waitForAI();
                            screen = screen::Menu;
                            autosave();
                            break;
                        case hudAction::None:
                            break;
                    }
                }
            }
            if (e.type == sf::Event::KeyPressed) {
                switch (e.key.code) {
                    case sf::Keyboard::Escape: 
                        waitForAI();
                        screen = screen::Menu; 
                        autosave();
                        break;
                    case sf::Keyboard::P: {
                        if (game.phase() == Phase::Playing && !aiThinking && !isAITurn()) {
                            int who = game.currentPlayer();
                            if (game.pass()) hud.push(who == 1 ? "Black passed." : "White passed.");
                        }
                        break;
                    }
                    case sf::Keyboard::Left: 
                        if (game.phase() == Phase::Playing && !aiThinking) {
                            performUndo();
                        }
                        break;
                    case sf::Keyboard::Right: 
                        if (game.phase() == Phase::Playing && !aiThinking) {
                            performRedo();
                        }
                        break;
                    case sf::Keyboard::N: 
                        if (aiThinking) break;
                        waitForAI();
                        autosave();
                        board.resetAnimation();
                        currentSavePath.clear(); // AI-assisted: see AI163
                        game.newGame(); 
                        viewingFinalBoard = false;
                        over = false;
                        prevPhase = game.phase();
                        hud.push("Board reset!"); 
                        break;
                    case sf::Keyboard::R: 
                        if (aiThinking) break;
                        if (!game.resign()) hud.push("The game is already over!"); 
                        break;
                    case sf::Keyboard::S: 
                        if (aiThinking) break;
                        saveGame(e.key.shift, false); //save as (shift + S)
                        break;
                    case sf::Keyboard::M:
                        break;
                    default: break;
                }
            }
        }
        sf::Vector2f mouseNow = window.mapPixelToCoords(sf::Mouse::getPosition(window));

        // AI-assisted: see AI149
        if (screen == screen::Game && isAITurn() && !aiThinking) {
            board.setHover(std::nullopt);
            AISearchInput input = game.captureAIInput();
            aiThinking = true;
            aiFuture = std::async(std::launch::async, [&game, input]() {
                return game.computeAIMove(input.board, input.color, input.lastMoveType);
            });
        }
        if (aiThinking && aiFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            int16_t moveId = aiFuture.get();
            aiThinking = false;
            if (screen == screen::Game && isAITurn()) {
                MoveInfo m = game.applyAIMove(moveId);
                if (m.result == MoveStatus::Success) {
                    if (m.is_pass) {
                        hud.push("AI passed.");
                    } else if (m.captured > 0) {
                        hud.push("Captured " + std::to_string(m.captured) + " stones!");
                        audio.playCapture();
                    } else {
                        audio.playStone();
                    }
                }
            }
        }

        // AI-assisted: see AI133, AI134
        game.syncPhase();
        Phase ph = game.phase();
        if (ph != prevPhase) {
            // std::cout << "phase " << static_cast<int>(prevPhase) << " -> " << static_cast<int>(ph) << "\n";   // temporary
            if (ph == Phase::Marking) {
                viewingFinalBoard = false;
                hud.push("Both players passed.\nClick the stone to mark dead.", 4.f);
            }
            if (ph == Phase::Finished && screen == screen::Game && !viewingFinalBoard) screen = screen::GameOver;
            if (ph == Phase::Finished) audio.playScore();
            prevPhase = ph;
        }
        if (screen == screen::GameOver) {
            goNewBtn.setHover(goNewBtn.contains(mouseNow));
            goViewBtn.setHover(goViewBtn.contains(mouseNow));
            goMenuBtn.setHover(goMenuBtn.contains(mouseNow));
        }

        if (screen == screen::Saved) saved.update(mouseNow);
        
        bool marking = (ph == Phase::Marking);
        resumeBtn.setHover(marking && resumeBtn.contains(mouseNow));
        doneBtn.setHover(marking && doneBtn.contains(mouseNow));
        hud.updateButtons(mouseNow, 800.f, makeHudStates());
        
        bool canResume = (gameStarted && game.phase() != Phase::Finished || hasSaveFile);
        menu.update(screen == screen::Settings ? sf::Vector2f(-1000.f, -1000.f) : mouseNow, canResume); // AI-assisted: see AI73 // no hover under the settings panel
        if (screen == screen::Settings) settingsUi.update(mouseNow);

        float dt = clock.restart().asSeconds();
        hud.update(dt);
        audio.update(dt);

        const theme& th = themes.current();
        window.clear(th.windowBg);

        if (screen != screen::Game) {
            if (const sf::Texture* tex = themes.menuBg()) window.draw(coverSprite(*tex, 1150.f, 800.f));
            if (th.menuDimAlpha > 0) { dim.setFillColor(sf::Color(0, 0, 0, th.menuDimAlpha)); window.draw(dim); }
        }
        
        switch (screen) { // AI-assisted: see AI49
            case screen::Menu: 
                menu.draw(window);
                break;

            case screen::Placeholder:
                textCentered(window, placeholderTitle, fonts.title_bold, 48, {575.f, 250.f}, th.accent);
                textCentered(window, "Coming soon", fonts.body, 26, {575.f, 340.f}, th.textPrimary);
                textCentered(window, "(Press Esc to go back)", fonts.body, 26, {575.f, 380.f}, th.textPrimary);
                break;
            
            case screen::Saved:
                saved.draw(window);
                break;

            case screen::Game: {
                // AI-assisted: see AI133
                Phase dp = game.phase();
                std::string headline, subline;
                if (dp == Phase::Marking) {
                    headline = "Mark dead stones";
                    subline = marginText(game.score());
                }
                else if (dp == Phase::Finished) {
                    if (auto who = game.resignedPlayer()) {
                        subline = (*who == Color::Black) ? "Black resigned" : "White resigned";
                        headline = (*who == Color::Black) ? "White wins" : "Black wins";
                    }
                    else {
                        double s = game.score();
                        headline = (s > 0) ? "White wins" : "Black wins";
                        subline = marginText(s);
                    }
                }
                std::optional<GridPos> last;
                // AI-assisted: see AI115
                if (auto m = game.lastMove()) last = GridPos{m -> first, m -> second};
                
                board.draw(window, stoneAt, game.currentPlayer(), last, isDead);
                hud.draw(window, 800.f, game.currentPlayer(), game.isGameOver(), game.blackStones(), game.whiteStones(), headline, subline);
                
                if (dp == Phase::Marking) {
                    resumeBtn.draw(window);
                    doneBtn.draw(window);
                }
                break;
            }
            
            case screen::GameOver: {
                // AI-assisted: see AI138, AI151
                box.setFillColor(withAlpha(th.hudPanel, 245));
                box.setOutlineColor(th.accent);
                divider.setFillColor(withAlpha(th.accent, 120));

                board.draw(window, stoneAt, game.currentPlayer(), std::nullopt, isDead);
                window.draw(overlay);
                window.draw(box);

                std::string result, detail;
                if (auto who = game.resignedPlayer()) {
                    double s = game.score();
                    result = (*who == Color::Black) ? "Black resigned" : "White resigned";
                    detail = (*who == Color::Black) ? "White wins" : "Black wins";
                }
                else {
                    double s = game.score();
                    if (s > 0.0) {
                        result = "White wins";
                        detail = marginText(s);
                    }
                    else if (s < 0.0) {
                        result = "Black wins";
                        detail = marginText(s);
                    }
                    else {
                        result = "Tie game";
                        detail = "Score is even (0.0)";
                    }
                }
                textCentered(window, "GAME OVER", fonts.title_bold, 52, {575.f, 230.f}, th.accent);
                textCentered(window, result, fonts.title_bold, 36, {575.f, 305.f}, th.textPrimary);
                textCentered(window, detail, fonts.body, 22, {575.f, 365.f}, mixColor(th.hudPanel, th.textPrimary, 0.8f));
                window.draw(divider);
                goNewBtn.draw(window);
                goViewBtn.draw(window);
                goMenuBtn.draw(window);
                break;
            }
            case screen::Settings:
                menu.draw(window);
                settingsUi.draw(window);
                break;
        }   
        window.display();
    }
}
