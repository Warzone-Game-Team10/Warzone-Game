#include "CommandProcessing.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <utility>
#include <algorithm>
#include <cctype>
#include <map>

namespace {
const std::string whitespace = " \t\r\n\f\v";
}

// parameterized constructor
Command::Command(const std::string& text) : text(text), tournamentConfig(nullptr) {}

// copy constructor: deep copies the tournament settings so each command owns its own
Command::Command(const Command& other)
    : ILoggable(other), Subject(other), text(other.text), effect(other.effect),
      tournamentConfig(other.tournamentConfig ? new TournamentConfig(*other.tournamentConfig) : nullptr) {}

// assignment operator: copies before freeing, so self-assignment and allocation failures are safe
Command& Command::operator=(const Command& other) {
    if (this != &other) {
        TournamentConfig* copy = other.tournamentConfig ? new TournamentConfig(*other.tournamentConfig) : nullptr;
        ILoggable::operator=(other);
        Subject::operator=(other);
        text = other.text;
        effect = other.effect;
        delete tournamentConfig;
        tournamentConfig = copy;
    }
    return *this;
}

// destructor
Command::~Command() { delete tournamentConfig; }

// returns the original command text
const std::string& Command::getText() const { return text; }

// returns the first word of the command without surrounding whitespace
std::string Command::getName() const {
    const auto start = text.find_first_not_of(whitespace);
    if (start == std::string::npos) return "";
    const auto end = text.find_first_of(whitespace, start);
    return text.substr(start, end == std::string::npos ? end : end - start);
}

// returns the argument after the command name without surrounding whitespace
std::string Command::getArgument() const {
    const auto start = text.find_first_not_of(whitespace);
    if (start == std::string::npos) return "";
    const auto nameEnd = text.find_first_of(whitespace, start);
    if (nameEnd == std::string::npos) return "";
    const auto argumentStart = text.find_first_not_of(whitespace, nameEnd);
    if (argumentStart == std::string::npos) return "";
    return text.substr(argumentStart, text.find_last_not_of(whitespace) - argumentStart + 1);
}

// returns the recorded command effect
const std::string& Command::getEffect() const { return effect; }

// stores the execution outcome or rejection message
void Command::saveEffect(const std::string& newEffect) { 
    effect = newEffect; 
    notify(this);// notify observer
}

// stream insertion operator
std::ostream& operator<<(std::ostream& out, const Command& command) {
    return out << "Command: " << command.text << "\n\nEffect: " << command.effect;
}



// default constructor
CommandProcessor::CommandProcessor() : CommandProcessor(std::cin) {}

// parameterized constructor
CommandProcessor::CommandProcessor(std::istream& input) : input(&input) {}

// copy constructor
CommandProcessor::CommandProcessor(const CommandProcessor& other) : input(other.input), Subject(other) {
    history.reserve(other.history.size());
    for (const auto& command : other.history) {
        history.push_back(std::make_unique<Command>(*command));
    }
}

// assignment operator
CommandProcessor& CommandProcessor::operator=(const CommandProcessor& other) {
    if (this != &other) {
        Subject::operator=(other); 
        CommandProcessor copy(other);
        history.swap(copy.history);
        input = other.input;
    }
    return *this;
}

// destructor
CommandProcessor::~CommandProcessor() = default;

/**
 * CommandProcessor reads the next input line, treating eof as the end of input.
 * Throws if reading fails for another reason
 */
bool CommandProcessor::readCommand(std::string& line) {
    try {
        std::getline(*input, line);
    } catch (const std::ios_base::failure&) {
        if (input->bad() || !input->eof()) {
            throw std::runtime_error("Failed to read command input.");
        }
    }
    if (input->bad() || (input->fail() && !input->eof())) {
        throw std::runtime_error("Failed to read command input.");
    }
    return !input->fail();
}

// saves a command in history and returns a pointer owned by the processor
Command* CommandProcessor::saveCommand(const std::string& line) {
    history.push_back(std::make_unique<Command>(line));

    //for observer pattern, attach the observers to the new command
    for (size_t i = 0; i < getObservers().size(); i++) {
        history.back()->attach(getObservers()[i]);
    }
    notify(this);// notify observer
    return history.back().get();
}

// reads and saves the next command, or returns nullptr at the end of input
Command* CommandProcessor::getCommand() {
    std::string line;
    return readCommand(line) ? saveCommand(line) : nullptr;
}

/**
 * Checks the command syntax and allowed states.
 * Stores a rejection effect if invalid; accepted commands keep their current effect
 */
bool CommandProcessor::validate(Command* command, const std::string& currentState) {
    /**
     * Stores a command name, its argument requirement, and its allowed states
     */
    struct Rule {
        std::string name;
        bool requiresArgument;
        std::vector<std::string> states;
    };
    static const Rule rules[] = {
        {"loadmap", true, {"start", "map loaded"}},
        {"validatemap", false, {"map loaded"}},
        {"addplayer", true, {"map validated", "players added"}},
        {"gamestart", false, {"players added"}},
        {"replay", false, {"win"}},
        {"quit", false, {"win"}},
        {"tournament", true, {"start"}}
    };
    const std::string name = command->getName();
    if (name.empty()) {
        command->saveEffect("Invalid command: input is empty.");
        return false;
    }
    for (const auto& rule : rules) {
        if (name != rule.name) continue;
        const bool hasArgument = !command->getArgument().empty();
        if (hasArgument != rule.requiresArgument) {
            command->saveEffect("Invalid command '" + name + "': " +
                                (rule.requiresArgument ? "an argument is required." : "no argument is allowed."));
            return false;
        }
        for (const auto& state : rule.states) {
            if (currentState == state) return name != "tournament" || validateTournament(command);
        }
        command->saveEffect("Command '" + name + "' is not allowed in state '" + currentState + "'.");
        return false;
    }
    command->saveEffect("Unknown command '" + name + "'.");
    return false;
}

// returns the number of saved commands
std::size_t CommandProcessor::getCommandCount() const { return history.size(); }

// returns the saved command at the given index; throws if the index is out of range
Command* CommandProcessor::getSavedCommand(std::size_t index) { return history.at(index).get(); }

// returns the saved command at the given index; throws if the index is out of range
const Command* CommandProcessor::getSavedCommand(std::size_t index) const { return history.at(index).get(); }

// stream insertion operator
std::ostream& operator<<(std::ostream& out, const CommandProcessor& processor) {
    out << "Command history (" << processor.history.size() << "):\n\n";
    for (const auto& command : processor.history) out << *command << "\n\n";
    return out;
}



// parameterized constructor
FileLineReader::FileLineReader(const std::string& filename)
    : filename(std::filesystem::absolute(filename).string()),
      input(std::make_unique<std::ifstream>()),
      nextPosition(0), exhausted(false) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(this->filename, error)) {
        throw std::runtime_error("Cannot open command file '" + this->filename + "'.");
    }
    input->open(this->filename, std::ios::binary);
    if (!input->is_open()) {
        throw std::runtime_error("Cannot open command file '" + this->filename + "'.");
    }
}

// copy constructor
FileLineReader::FileLineReader(const FileLineReader& other) : FileLineReader(other.filename) {
    nextPosition = other.nextPosition;
    exhausted = other.exhausted;
    if (!exhausted) {
        input->seekg(nextPosition);
        if (!*input) {
            throw std::runtime_error("Cannot position copied command file '" + filename + "'.");
        }
    }
}

// assignment operator
FileLineReader& FileLineReader::operator=(const FileLineReader& other) {
    if (this != &other) {
        FileLineReader copy(other);
        filename.swap(copy.filename);
        input.swap(copy.input);
        std::swap(nextPosition, copy.nextPosition);
        std::swap(exhausted, copy.exhausted);
    }
    return *this;
}

// destructor
FileLineReader::~FileLineReader() = default;

/**
 * FileLineReader reads the next file line and tracks the position for reader copies.
 * Returns false at eof and throws on a read or position failure
 */
bool FileLineReader::readLineFromFile(std::string& line) {
    if (exhausted) return false;
    std::getline(*input, line);
    if (input->bad() || (input->fail() && !input->eof())) {
        throw std::runtime_error("Failed to read command file '" + filename + "'.");
    }
    exhausted = input->eof();
    if (input->fail()) return false;
    if (!exhausted) {
        nextPosition = input->tellg();
        if (nextPosition == std::streamoff(-1)) {
            throw std::runtime_error("Cannot determine position in command file '" + filename + "'.");
        }
    }
    return true;
}

// stream insertion operator
std::ostream& operator<<(std::ostream& out, const FileLineReader& reader) {
    return out << "Command file: " << reader.filename << "\nExhausted: " << reader.exhausted;
}

// parameterized constructor
FileCommandProcessorAdapter::FileCommandProcessorAdapter(const std::string& filename)
    : reader(std::make_unique<FileLineReader>(filename)) {}

// copy constructor
FileCommandProcessorAdapter::FileCommandProcessorAdapter(const FileCommandProcessorAdapter& other)
    : CommandProcessor(other), reader(std::make_unique<FileLineReader>(*other.reader)) {}

// assignment operator
FileCommandProcessorAdapter& FileCommandProcessorAdapter::operator=(const FileCommandProcessorAdapter& other) {
    if (this != &other) {
        auto replacement = std::make_unique<FileLineReader>(*other.reader);
        CommandProcessor::operator=(other);
        reader.swap(replacement);
    }
    return *this;
}

// destructor
FileCommandProcessorAdapter::~FileCommandProcessorAdapter() = default;

// reads the next command line through the file reader
bool FileCommandProcessorAdapter::readCommand(std::string& line) {
    return reader->readLineFromFile(line);
}

// stream insertion operator
std::ostream& operator<<(std::ostream& out, const FileCommandProcessorAdapter& adapter) {
    return out << *adapter.reader << '\n' << static_cast<const CommandProcessor&>(adapter);
}


// ======== Logging Observer part ========

//Text logged when a command's effect is saved. 
std::string Command::stringToLog() const {
    return "SaveEffect: " + effect;
}

//Text logged when a command is saved: only the newest command.
std::string CommandProcessor::stringToLog() const {
    if (history.empty()){
      return "Command: (none)";  
    } 
    return "SaveCommand(): " + history.back()->getText();
}
// Attach to all saved commands as well as the command reader.
void CommandProcessor::attach(Observer* observer) {
    Subject::attach(observer);
    for (const auto& command : history) command->attach(observer);
}

// Detach without transferring or deleting observer ownership.
void CommandProcessor::detach(Observer* observer) {
    Subject::detach(observer);
    for (const auto& command : history) command->detach(observer);
}


/**
 * ==========================================================================================
 * TOURNAMENT COMMAND
 * ==========================================================================================
 */

namespace {
// the four flags a tournament command uses, in the order missing flags are reported
const std::vector<std::string> tournamentFlags = {"-M", "-P", "-G", "-D"};

// the computer strategies a tournament accepts, spelled the way they are reported
const std::vector<std::string> tournamentStrategies = {"Aggressive", "Benevolent", "Neutral", "Cheater"};

// the hint added to strategy errors, listing the strategies above
const std::string strategyHint = "Use Aggressive, Benevolent, Neutral or Cheater.";

// returns whether a token looks like a flag: a dash followed by a letter, so "-2" stays a value
bool looksLikeFlag(const std::string& token) {
    return token.size() >= 2 && token[0] == '-' && std::isalpha(static_cast<unsigned char>(token[1]));
}

// splits text on whitespace and commas, dropping empty pieces
std::vector<std::string> splitTokens(const std::string& text) {
    std::vector<std::string> tokens;
    std::string current;
    for (char character : text) {
        if (character == ',' || whitespace.find(character) != std::string::npos) {
            if (!current.empty()) tokens.push_back(current);
            current.clear();
        } else {
            current += character;
        }
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

// joins items with ", " between them
std::string joinWithCommas(const std::vector<std::string>& items) {
    std::string joined;
    for (const std::string& item : items) joined += (joined.empty() ? "" : ", ") + item;
    return joined;
}

// returns a lowercase copy of text
std::string toLower(const std::string& text) {
    std::string lower = text;
    for (char& character : lower) character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    return lower;
}

// reads a flag's single value as a whole number in [low, high]; stores an error and returns false otherwise
bool readWholeNumber(const std::string& flag, const std::vector<std::string>& values,
                     int low, int high, int& result, std::string& error) {
    const std::string rangeMessage =
        flag + " must be a whole number from " + std::to_string(low) + " to " + std::to_string(high) + ".";
    if (values.size() != 1) {
        error = rangeMessage + " Got " + std::to_string(values.size()) + " values.";
        return false;
    }
    const std::string& text = values.front();
    const bool allDigits = !text.empty() && text.size() <= 3 &&
        text.find_first_not_of("0123456789") == std::string::npos;
    if (!allDigits) {
        error = rangeMessage + " Got '" + text + "'.";
        return false;
    }
    result = std::stoi(text);
    if (result < low || result > high) {
        error = rangeMessage + " Got " + text + ".";
        return false;
    }
    return true;
}

/**
 * groups the values that follow each flag; rejects unknown, repeated, or missing flags
 * and any text before the first flag
 */
bool groupFlagValues(const std::string& argument,
                     std::map<std::string, std::vector<std::string>>& values, std::string& error) {
    std::string currentFlag;
    for (const std::string& token : splitTokens(argument)) {
        if (!looksLikeFlag(token)) {
            if (currentFlag.empty()) {
                error = "Unexpected '" + token + "' before the first flag.";
                return false;
            }
            values[currentFlag].push_back(token);
            continue;
        }
        if (std::find(tournamentFlags.begin(), tournamentFlags.end(), token) == tournamentFlags.end()) {
            error = "Unknown flag '" + token + "'. Use -M, -P, -G and -D.";
            return false;
        }
        if (values.count(token)) {
            error = "Flag " + token + " is given more than once.";
            return false;
        }
        values[token]; // record the flag even if no values follow, so it counts as present
        currentFlag = token;
    }
    for (const std::string& flag : tournamentFlags) {
        if (!values.count(flag)) {
            error = "Missing flag " + flag + ".";
            return false;
        }
    }
    return true;
}

// reads -M: 1 to 5 different map files
bool readMapFiles(const std::vector<std::string>& values, std::vector<std::string>& maps, std::string& error) {
    if (values.empty() || values.size() > 5) {
        error = "-M needs 1 to 5 map files. Got " + std::to_string(values.size()) + ".";
        return false;
    }
    for (const std::string& map : values) {
        if (std::find(maps.begin(), maps.end(), map) != maps.end()) {
            error = "Map '" + map + "' is listed more than once. Maps must be different.";
            return false;
        }
        maps.push_back(map);
    }
    return true;
}

// reads -P: 2 to 4 different computer strategies, ignoring case and storing the reported spelling
bool readStrategies(const std::vector<std::string>& values, std::vector<std::string>& strategies,
                    std::string& error) {
    if (values.size() < 2 || values.size() > 4) {
        error = "-P needs 2 to 4 strategies. Got " + std::to_string(values.size()) + ".";
        return false;
    }
    for (const std::string& name : values) {
        if (toLower(name) == "human") {
            error = "Human players cannot take part in a tournament. " + strategyHint;
            return false;
        }
        const auto match = std::find_if(tournamentStrategies.begin(), tournamentStrategies.end(),
            [&name](const std::string& strategy) { return toLower(strategy) == toLower(name); });
        if (match == tournamentStrategies.end()) {
            error = "Unknown strategy '" + name + "'. " + strategyHint;
            return false;
        }
        if (std::find(strategies.begin(), strategies.end(), *match) != strategies.end()) {
            error = "Strategy '" + *match + "' is listed more than once. Strategies must be different.";
            return false;
        }
        strategies.push_back(*match);
    }
    return true;
}
}

// default constructor: no maps, no strategies, zero games and turns
TournamentConfig::TournamentConfig() : numberOfGames(0), maxTurns(0) {}

// copy constructor
TournamentConfig::TournamentConfig(const TournamentConfig& other) = default;

// assignment operator
TournamentConfig& TournamentConfig::operator=(const TournamentConfig& other) = default;

// destructor
TournamentConfig::~TournamentConfig() = default;

// returns the map files in the order given
const std::vector<std::string>& TournamentConfig::getMapFiles() const { return mapFiles; }

// returns the strategy names, capitalized
const std::vector<std::string>& TournamentConfig::getStrategies() const { return strategies; }

// returns the number of games played on each map
int TournamentConfig::getNumberOfGames() const { return numberOfGames; }

// returns the number of turns after which a game is a draw
int TournamentConfig::getMaxTurns() const { return maxTurns; }

/**
 * Parses "-M <maps> -P <strategies> -G <games> -D <turns>".
 * Flags may come in any order but each exactly once; lists may use commas, spaces, or both.
 * Fills config only when every rule holds; otherwise stores the first problem found in error
 */
bool TournamentConfig::parse(const std::string& argument, TournamentConfig& config, std::string& error) {
    std::map<std::string, std::vector<std::string>> values;
    if (!groupFlagValues(argument, values, error)) return false;

    TournamentConfig parsed;
    if (!readMapFiles(values["-M"], parsed.mapFiles, error)) return false;
    if (!readStrategies(values["-P"], parsed.strategies, error)) return false;
    if (!readWholeNumber("-G", values["-G"], 1, 5, parsed.numberOfGames, error)) return false;
    if (!readWholeNumber("-D", values["-D"], 10, 50, parsed.maxTurns, error)) return false;

    config = parsed;
    return true;
}

// stream insertion operator: prints the "Tournament mode:" header of the results report
std::ostream& operator<<(std::ostream& out, const TournamentConfig& config) {
    return out << "Tournament mode:\n"
               << "M: " << joinWithCommas(config.mapFiles) << '\n'
               << "P: " << joinWithCommas(config.strategies) << '\n'
               << "G: " << config.numberOfGames << '\n'
               << "D: " << config.maxTurns << '\n';
}

// checks a tournament command's arguments and saves the reason as its effect when they are invalid
bool CommandProcessor::validateTournament(Command* command) {
    TournamentConfig config;
    std::string error;
    if (!TournamentConfig::parse(command->getArgument(), config, error)) {
        command->saveEffect("Invalid tournament command: " + error);
        return false;
    }
    command->setTournamentConfig(config);
    return true;
}

// returns the parsed tournament settings, or nullptr if this is not an accepted tournament command
const TournamentConfig* Command::getTournamentConfig() const { return tournamentConfig; }

// stores a copy of the parsed tournament settings, replacing any previous ones
void Command::setTournamentConfig(const TournamentConfig& config) {
    TournamentConfig* copy = new TournamentConfig(config);
    delete tournamentConfig;
    tournamentConfig = copy;
}
