#include "TournamentDriver.h"
#include "CommandProcessing.h"
#include "GameEngine.h"
#include "LoggingObserver.h"

#include <algorithm>
#include <exception>
#include <fstream>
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
const std::string LOG_FILE = "gamelog.txt";

// throws a test failure with the given message when a condition is false
void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error("Tournament check failed: " + message);
    }
}

// reads the current contents of gamelog.txt, or returns an empty string if it does not exist yet
std::string readLogFile() {
    std::ifstream in(LOG_FILE);
    if (!in) {
        return "";
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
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

// reads the valid file: its single tournament command is accepted, runs to "win", and records the report
const Command* demonstrateValidFile(FileCommandProcessorAdapter& processor, LogObserver& logger) {
    std::cout << "\n--- File input: " << VALID_FILE << " ---\n";
    const std::string state = runStartup(processor, logger);

    check(state == "win", "the engine reaches win after running the tournament");
    check(processor.getCommandCount() == 1, "the valid file holds one command");
    const Command* command = processor.getSavedCommand(0);
    const TournamentConfig* config = command->getTournamentConfig();
    check(config != nullptr, "the valid tournament command is accepted");
    // validation records no effect on success, so an effect shows the engine ran the tournament handler
    check(!command->getEffect().empty(), "the engine hands the tournament to its handler");
    check(config->getMapFiles().size() == 3, "three map files are read");
    check(config->getStrategies().size() == 4, "four strategies are read");
    check(config->getNumberOfGames() == 3 && config->getMaxTurns() == 30, "-G 3 and -D 30 are read");
    std::cout << "\n  Parsed settings:\n" << *config;
    return command;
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


// verifies that a syntactically valid tournament with an invalid map is rejected by GameEngine
void demonstrateInvalidMapRejection(LogObserver& logger) {
    std::cout << "\n--- Invalid map rejection during tournament execution ---\n";
    std::istringstream typed("tournament -M tests/invalid_maps/arbitrary_text.map -P Aggressive Cheater -G 1 -D 10\n");
    CommandProcessor console(typed);
    const std::string state = runStartup(console, logger);

    check(console.getCommandCount() == 1, "the invalid-map tournament command is recorded");
    const Command* command = console.getSavedCommand(0);
    check(command->getTournamentConfig() != nullptr, "the command passes parsing before map loading");
    check(command->getEffect().rfind("Error: could not load map file", 0) == 0,
          "GameEngine rejects the invalid map file");
    check(state == "start", "the engine stays in start when a tournament map is rejected");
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

// prints and verifies the actual tournament results report and confirms it was written to gamelog.txt
std::vector<std::vector<std::string>> demonstrateResultsReport(const Command& command,
                                                               const std::string& newLogContent) {
    std::cout << "\n--- Tournament results report ---\n";
    const TournamentConfig* config = command.getTournamentConfig();
    check(config != nullptr, "the executed tournament command has parsed settings");

    const std::string& report = command.getEffect();
    std::cout << report;

    check(report.rfind("Tournament mode:\n", 0) == 0, "the report starts with the tournament mode header");
    const std::size_t resultsPos = report.find("Results:\n");
    check(resultsPos != std::string::npos, "the report contains the results table");

    std::istringstream tableStream(report.substr(resultsPos + std::string("Results:\n").size()));
    std::string headerLine;
    check(static_cast<bool>(std::getline(tableStream, headerLine)) && !headerLine.empty(),
          "the results table has a header row");
    for (int game = 1; game <= config->getNumberOfGames(); ++game) {
        check(headerLine.find("Game " + std::to_string(game)) != std::string::npos,
              "the header row includes Game " + std::to_string(game));
    }

    const std::vector<std::string>& maps = config->getMapFiles();
    const std::vector<std::string>& strategies = config->getStrategies();
    const std::size_t expectedGames = static_cast<std::size_t>(config->getNumberOfGames());
    std::vector<std::vector<std::string>> allResults;

    for (const std::string& mapFile : maps) {
        std::string rowLine;
        check(static_cast<bool>(std::getline(tableStream, rowLine)) && !rowLine.empty(),
              "the results table has a row for " + mapFile);

        std::istringstream rowStream(rowLine);
        std::string rowMap;
        check(static_cast<bool>(rowStream >> rowMap) && rowMap == mapFile,
              "results row starts with map " + mapFile);

        std::vector<std::string> results;
        std::string outcome;
        while (rowStream >> outcome) {
            const bool isStrategy = std::find(strategies.begin(), strategies.end(), outcome) != strategies.end();
            check(outcome == "Draw" || isStrategy,
                  "unexpected outcome '" + outcome + "' for map " + mapFile);
            results.push_back(outcome);
        }
        check(results.size() == expectedGames,
              mapFile + " has " + std::to_string(expectedGames) + " results");
        allResults.push_back(results);
    }

    std::string extraLine;
    check(!std::getline(tableStream, extraLine), "the results table has no extra rows");
    check(newLogContent.find("SaveEffect: " + report) != std::string::npos,
          "the tournament report appears in gamelog.txt");
    return allResults;
}

// verifies that games reaching the max turn limit without a winner end as Draw
void demonstrateDrawTournament(LogObserver& logger) {
    std::cout << "\n--- Draw outcome after reaching max turns (-D 10) ---\n";
    const std::size_t logSizeBefore = readLogFile().size();

    std::istringstream typed("tournament -M canada/canada.map -P Benevolent Neutral -G 2 -D 10\n");
    CommandProcessor console(typed);
    const std::string state = runStartup(console, logger);

    check(state == "win", "the draw tournament ends in win after completing its games");
    check(console.getCommandCount() == 1, "the draw tournament command is recorded");
    const Command* command = console.getSavedCommand(0);
    check(command->getTournamentConfig() != nullptr, "the draw tournament command is accepted");

    const std::string logAfter = readLogFile();
    check(logAfter.size() >= logSizeBefore, "gamelog.txt grew after running the draw tournament");
    const std::string newLogContent = logAfter.substr(logSizeBefore);

    const std::vector<std::vector<std::string>> rows = demonstrateResultsReport(*command, newLogContent);
    check(rows.size() == 1 && rows[0] == std::vector<std::string>{"Draw", "Draw"},
          "both games end as Draw after reaching the turn limit");
}

}

// demonstrates the tournament command from files and console input, then verifies the actual results report
bool testTournament() {
    std::cout << "\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-= Part 2: Tournament Mode =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n";
    try {
        LogObserver logger;
        const std::size_t logSizeBefore = readLogFile().size();

        FileCommandProcessorAdapter validProcessor(VALID_FILE);
        const Command* validCommand = demonstrateValidFile(validProcessor, logger);

        const std::string logAfterValid = readLogFile();
        check(logAfterValid.size() >= logSizeBefore, "gamelog.txt grew after running the tournament");
        const std::string newLogContent = logAfterValid.substr(logSizeBefore);

        demonstrateInvalidFile(logger);
        demonstrateInvalidMapRejection(logger);
        demonstrateConsoleInput(logger);
        demonstrateResultsReport(*validCommand, newLogContent);
        demonstrateDrawTournament(logger);
    } catch (const std::exception& error) {
        std::cout << "FAIL: " << error.what() << '\n';
        return false;
    }
    std::cout << "\nPASS: tournament command checks\n";
    return true;
}