#include "Issue28Driver.h"
#include "MapDriver.h"
#include "CardsDriver.h"
#include "PlayerDriver.h"
#include "PlayerStrategyDriver.h"
#include "OrdersDriver.h"
#include "GameEngineDriver.h"
#include "GameEngine.h"
#include "CommandProcessingDriver.h"
#include "CommandProcessing.h"
#include "LoggingObserverDriver.h"
#include "TournamentDriver.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>

namespace {

void printUsage(std::ostream& out, const char* program) {
    out << "Usage: " << program << " -console\n"
        << "       " << program << " -startup\n"
        << "       " << program << " -file <filename>\n"
        << "       " << program << " [map|player|playerstrategy|orders|cards|startup|gameplay|tournament|all] [maps-directory]\n"
        << "       " << program << " [gameengine|commands]\n"
        << "       " << program << " --help\n"
        << "Defaults: all tests, maps/ directory\n"
        << "Available components: map, player, playerstrategy, orders, cards, startup, gameplay, tournament, gameengine, commands\n"
        << "commands: run command-processing tests.\n"
        << "startup: run the scripted startup-phase demonstration.\n"
        << "tournament: run the tournament command demonstration.\n"
        << "all: run all tests.\n"
        << "-console: type game commands in the terminal.\n"
        << "-startup: interactively run the game startup phase.\n"
        << "-file <filename>: read game commands from a text file.\n"
        << "Use one option per run. Only -console, -startup, and gameengine wait for keyboard input.\n";
}

int usageError(const char* program, const char* message) {
    std::cerr << "Error: " << message << '\n';
    printUsage(std::cerr, program);
    return 1;
}

}

int main(int argc, char* argv[]) {
    const std::string_view command = argc > 1 ? argv[1] : "all";

    if (argc == 2 && command == "--help") {
        printUsage(std::cout, argv[0]);
        return 0;
    }

    try {
        if (command == "-console") {
            if (argc != 2) {
                return usageError(argv[0], "-console accepts no additional arguments or input modes.");
            }
            demonstrateConsoleCommands();
            return 0;
        }
        if (command == "-startup") {
            if (argc != 2) {
                return usageError(argv[0], "-startup accepts no additional arguments or input modes.");
            }
            LogObserver::resetLog();
            LogObserver logger;
            GameEngine engine;
            CommandProcessor processor;
            engine.attach(&logger);
            engine.setCommandProcessor(&processor);
            engine.startupPhase();
            if (engine.getCurrentStateName() == "assign reinforcement") engine.mainGameLoop();
            while (engine.getCurrentStateName() == "win") {
                std::cout << "Enter replay or quit: ";
                Command* next = processor.getCommand();
                if (!next) break;
                if (!engine.processCommand(*next)) continue;
                if (engine.getCurrentStateName() == "start") {
                    engine.startupPhase();
                    if (engine.getCurrentStateName() == "assign reinforcement") engine.mainGameLoop();
                }
            }
            return 0;
        }
        if (command == "-file") {
            if (argc != 3 || std::string_view(argv[2]).empty() || std::string_view(argv[2]).starts_with("-")) {
                return usageError(argv[0], "-file requires one filename and no additional input mode.");
            }
            demonstrateFileCommands(argv[2]);
            return 0;
        }

        const bool acceptsMapDirectory =
            command == "map" || command == "player" || command == "orders" || command == "all";
        const bool knownComponent =
            acceptsMapDirectory || command == "cards" || command == "startup" || command == "gameplay" ||
            command == "gameengine" || command == "commands" || command == "logging" || command == "issue28" ||
            command == "playerstrategy" || command == "tournament";
        if (!knownComponent || argc > 3 ||
            (argc == 3 && (!acceptsMapDirectory || std::string_view(argv[2]).starts_with("-")))) {
            return usageError(argv[0], "Invalid driver or launch arguments.");
        }

        const std::filesystem::path mapDirectory =
            argc == 3 ? argv[2] : "maps";

        std::cout << "============================ COMP 345 - Warzone tests ============================\n"
                  << "Running: " << command << "\n\n";

        bool passed = true;

        if (command == "issue28") {
            passed = testIssue28();
        }
        if (command == "playerstrategy" || command == "all") {
            std::cout << "-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 1: Player Strategy =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";
            passed = testPlayerStrategy();
        }

        // Part 1: Map
        if (command == "map" || command == "all") {
            std::cout << "-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 1: Map -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";
            if (!testMaps(mapDirectory)) {
                passed = false;
            }
        }

        // Part 2: Player
        if (command == "player" || command == "all") {
            std::cout << "\n-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 2: Player -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";

            if (!testPlayer(mapDirectory / "nyc" / "NYC.map")) {
                passed = false;
            }
        }

        // Part 3: Orders
        if (command == "orders" || command == "all") {
            std::cout << "\n-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=- Part 3: Orders -=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";

            if (!testOrders()) {
                passed = false;
            }
        }

        // Part 4: Cards
        if (command == "cards" || command == "all") {
            std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=- Part 4: Cards =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-\n";

            if (!testCards()) {
                passed = false;
            }
        }

        if (command == "startup" || command == "all") {
            std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Game Startup =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-\n";
            if (!testStartupPhase()) {
                passed = false;
            }
        }

        // ASSIGNMENT 2 : PART 3 ...
        if (command == "gameplay" || command == "all") {
            std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 3: Game Play & Main Loop =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-\n";
            passed = testMainGameLoop() && passed;
        }



        // Part 5: Game Engine
        // doesnt run make run-engine cause it requirse user input
        if (command == "gameengine") {
            std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 5: Game Engine =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";

            testGameStates();
        }

        if (command == "commands" || command == "all") {
            passed = testCommandProcessing() && passed;
        }

        // ASSIGNMENT 3 - PART 2 : tournament command
        if (command == "tournament" || command == "all") {
            passed = testTournament() && passed;
        }


    // Part 5: Logging observer
        if (command == "logging" || command == "all") {
            std::cout << "\n=-=-=-=-=-=-=-= Part 5: Logging Observer =-=-=-=-=-=-=-=\n";

            if (!testLoggingObserver()) {
                passed = false;
            }
        }

        std::cout << (passed ? "\nALL SELECTED TESTS PASSED\n"
                             : "\nSELECTED TESTS FAILED\n");

        return passed ? 0 : 1;
        
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
