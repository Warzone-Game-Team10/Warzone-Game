#include "TournamentDriver.h"
#include "CommandProcessing.h"
#include "GameEngine.h"
#include "LoggingObserver.h"

#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * ==========================================================================================
 * TOURNAMENT COMMAND
 * ==========================================================================================
 */

namespace {

const std::string VALID_FILE = "commands/tournament_valid.txt";
const std::string INVALID_FILE = "commands/tournament_invalid.txt";

// throws a test failure with the given message when a condition is false
void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error("Tournament check failed: " + message);
    }
}

// runs the startup phase on a fresh engine until the processor runs out of commands, and returns the final state
std::string runStartup(CommandProcessor& processor, LogObserver& logger) {
    GameEngine engine;
    engine.attach(&logger);
    engine.setCommandProcessor(&processor);
    engine.startupPhase();
    std::cout << "\n  Engine ends in state: " << engine.getCurrentStateName() << "\n";
    return engine.getCurrentStateName();
}

// reads the valid file: its single tournament command is accepted and carries the parsed settings
const TournamentConfig* demonstrateValidFile(FileCommandProcessorAdapter& processor, LogObserver& logger) {
    std::cout << "\n--- File input: " << VALID_FILE << " ---\n";
    runStartup(processor, logger);

    check(processor.getCommandCount() == 1, "the valid file holds one command");
    const TournamentConfig* config = processor.getSavedCommand(0)->getTournamentConfig();
    check(config != nullptr, "the valid tournament command is accepted");
    // validation records no effect on success, so an effect shows the engine ran the tournament handler
    check(!processor.getSavedCommand(0)->getEffect().empty(), "the engine hands the tournament to its handler");
    check(config->getMapFiles().size() == 3, "three map files are read");
    check(config->getStrategies().size() == 4, "four strategies are read");
    check(config->getNumberOfGames() == 3 && config->getMaxTurns() == 30, "-G 3 and -D 30 are read");
    std::cout << "\n  Parsed settings:\n" << *config;
    return config;
}

// reads the invalid file: every command is rejected with its reason and the engine stays in "start"
void demonstrateInvalidFile(LogObserver& logger) {
    std::cout << "\n--- File input: " << INVALID_FILE << " ---\n";
    FileCommandProcessorAdapter processor(INVALID_FILE);
    const std::string state = runStartup(processor, logger);

    check(processor.getCommandCount() == 15, "every line of the invalid file is read");
    for (std::size_t i = 0; i < processor.getCommandCount(); ++i) {
        const Command* command = processor.getSavedCommand(i);
        check(command->getTournamentConfig() == nullptr, "invalid command " + std::to_string(i + 1) + " has no settings");
        // a bare "tournament" fails the general argument check; the others fail tournament parsing
        check(command->getEffect().rfind("Invalid ", 0) == 0,
              "invalid command " + std::to_string(i + 1) + " is rejected with a reason");
    }
    check(state == "start", "the engine stays in start after rejected tournaments");
}

/**
 * types commands as a player would at the console: a valid tournament in any flag order with
 * commas and lowercase names, then a tournament outside the start state, which is rejected
 */
void demonstrateConsoleInput(LogObserver& logger) {
    std::cout << "\n--- Console input: flags in any order, commas, lowercase strategy names ---\n";
    std::istringstream typed("tournament -P aggressive,cheater -D 10 -G 1 -M canada/canada.map\n");
    CommandProcessor console(typed);
    runStartup(console, logger);

    const TournamentConfig* config = console.getSavedCommand(0)->getTournamentConfig();
    check(config != nullptr, "the console tournament command is accepted");
    check(config->getStrategies() == std::vector<std::string>{"Aggressive", "Cheater"},
          "strategy names are capitalized");

    std::cout << "\n--- Console input: tournament after loadmap ---\n";
    std::istringstream typedLate("loadmap canada/canada.map\n"
                                 "tournament -M canada/canada.map -P Aggressive Cheater -G 1 -D 10\n");
    CommandProcessor lateConsole(typedLate);
    runStartup(lateConsole, logger);

    const Command* late = lateConsole.getSavedCommand(1);
    check(late->getTournamentConfig() == nullptr, "a tournament outside start has no settings");
    check(late->getEffect().find("not allowed in state 'map loaded'") != std::string::npos,
          "a tournament is only allowed in the start state");
}

// prints the results report for the valid settings, filled with sample winners to show its layout
void demonstrateResultsReport(const TournamentConfig& config) {
    std::cout << "\n--- Results report layout (sample winners) ---\n";
    const std::vector<std::vector<std::string>> winners = {
        {"Aggressive", "Draw", "Cheater"},
        {"Cheater", "Cheater", "Draw"},
        {"Draw", "Aggressive", "Cheater"},
    };
    const std::string report = GameEngine::formatTournamentResults(config, winners);
    std::cout << report;
    check(report.rfind("Tournament mode:\n", 0) == 0, "the report starts with the tournament mode header");
    check(report.find("Results:\n") != std::string::npos, "the report contains the results table");
}

}

// demonstrates the tournament command from files and console input, then the results report layout
bool testTournament() {
    std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 2: Tournament Mode =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";
    try {
        LogObserver logger;
        FileCommandProcessorAdapter validProcessor(VALID_FILE);
        const TournamentConfig* config = demonstrateValidFile(validProcessor, logger);
        demonstrateInvalidFile(logger);
        demonstrateConsoleInput(logger);
        demonstrateResultsReport(*config);
    } catch (const std::exception& error) {
        std::cout << "FAIL: " << error.what() << '\n';
        return false;
    }
    std::cout << "\nPASS: tournament command checks\n";
    return true;
}
