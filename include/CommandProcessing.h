#pragma once

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include "LoggingObserver.h"

/**
 * ==========================================================================================
 * TOURNAMENT COMMAND
 * ==========================================================================================
 */

/**
 * The TournamentConfig class stores the settings of a tournament command:
 * the map files, the computer player strategies, the number of games per map,
 * and the maximum number of turns per game
 */
class TournamentConfig {
private:
    std::vector<std::string> mapFiles;
    std::vector<std::string> strategies;
    int numberOfGames;
    int maxTurns;

public:
    TournamentConfig(); // default constructor: no maps, no strategies, zero games and turns
    TournamentConfig(const TournamentConfig& other); // copy constructor
    TournamentConfig& operator=(const TournamentConfig& other); // assignment operator
    ~TournamentConfig(); // destructor

    const std::vector<std::string>& getMapFiles() const; // returns the map files in the order given
    const std::vector<std::string>& getStrategies() const; // returns the strategy names, capitalized
    int getNumberOfGames() const; // returns the number of games played on each map
    int getMaxTurns() const; // returns the number of turns after which a game is a draw

    /**
     * parses the text after "tournament"; on success fills config and returns true,
     * otherwise leaves config unchanged, stores the reason in error and returns false
     */
    static bool parse(const std::string& argument, TournamentConfig& config, std::string& error);

    // stream insertion operator: prints the "Tournament mode:" header of the results report
    friend std::ostream& operator<<(std::ostream& out, const TournamentConfig& config);
};

/**
 * The Command class stores a game command and its recorded effect
 */
class Command: public ILoggable, public Subject {
private:
    std::string text;
    std::string effect;
    TournamentConfig* tournamentConfig; // owned; set only when a tournament command is accepted

public:
    explicit Command(const std::string& text = ""); // parameterized constructor
    Command(const Command& other); // copy constructor
    Command& operator=(const Command& other); // assignment operator
    ~Command(); // destructor

    const std::string& getText() const; // returns the original command text
    std::string getName() const; // returns the command name without surrounding whitespace
    std::string getArgument() const; // returns the text after the command name without surrounding whitespace
    const std::string& getEffect() const; // returns the recorded command effect
    void saveEffect(const std::string& effect); // stores the execution outcome or rejection message

    // returns the parsed tournament settings, or nullptr if this is not an accepted tournament command
    const TournamentConfig* getTournamentConfig() const;
    // stores a copy of the parsed tournament settings, replacing any previous ones
    void setTournamentConfig(const TournamentConfig& config);

    // stream insertion operator
    friend std::ostream& operator<<(std::ostream& out, const Command& command);

    std::string stringToLog() const override; // Inheriting the function from ILoggable

};

/**
 * The CommandProcessor class reads, stores, and validates game commands
 */
class CommandProcessor : public ILoggable, public Subject {
private:
    std::istream* input;
    std::vector<std::unique_ptr<Command>> history;

    // checks a tournament command's arguments and saves the reason as its effect when they are invalid
    bool validateTournament(Command* command);

protected:
    // reads the next input line and returns false at the end of input
    virtual bool readCommand(std::string& line);

    // adds a command to history and returns a pointer owned by the processor
    Command* saveCommand(const std::string& line);

public:
    CommandProcessor(); // default constructor
    explicit CommandProcessor(std::istream& input); // parameterized constructor
    CommandProcessor(const CommandProcessor& other); // copy constructor
    CommandProcessor& operator=(const CommandProcessor& other); // assignment operator
    virtual ~CommandProcessor(); // destructor

    // reads and saves the next command, or returns nullptr at the end of input
    // Registrations cover future and already saved commands.
    void attach(Observer* observer) override;
    void detach(Observer* observer) override;
    Command* getCommand();

    // checks a non-null command against syntax and state rules, saving rejection effects
    bool validate(Command* command, const std::string& currentState);

    // returns the number of saved commands
    std::size_t getCommandCount() const;

    // returns a command owned by the processor; throws if the index is out of range
    Command* getSavedCommand(std::size_t index);

    // returns a read-only command; throws if the index is out of range
    const Command* getSavedCommand(std::size_t index) const;

    // stream insertion operator
    friend std::ostream& operator<<(std::ostream& out, const CommandProcessor& processor);

    std::string stringToLog() const override; // Inheriting the function from ILoggable

};

/**
 * The FileLineReader class reads command file lines in order
 */
class FileLineReader {
private:
    std::string filename;
    std::unique_ptr<std::ifstream> input;
    std::streamoff nextPosition;
    bool exhausted;

public:
    explicit FileLineReader(const std::string& filename); // parameterized constructor
    FileLineReader(const FileLineReader& other); // copy constructor
    FileLineReader& operator=(const FileLineReader& other); // assignment operator
    ~FileLineReader(); // destructor

    // reads the next line, returns false at eof, and throws on a read failure
    bool readLineFromFile(std::string& line);

    // stream insertion operator
    friend std::ostream& operator<<(std::ostream& out, const FileLineReader& reader);
};

/**
 * The FileCommandProcessorAdapter class adapts file input to the command processor
 */
class FileCommandProcessorAdapter : public CommandProcessor {
private:
    std::unique_ptr<FileLineReader> reader;

    // reads the next command line through the file reader
    bool readCommand(std::string& line) override;

public:
    explicit FileCommandProcessorAdapter(const std::string& filename); // parameterized constructor
    FileCommandProcessorAdapter(const FileCommandProcessorAdapter& other); // copy constructor
    FileCommandProcessorAdapter& operator=(const FileCommandProcessorAdapter& other); // assignment operator
    ~FileCommandProcessorAdapter() override; // destructor
    
    // stream insertion operator
    friend std::ostream& operator<<(std::ostream& out, const FileCommandProcessorAdapter& adapter);
};
