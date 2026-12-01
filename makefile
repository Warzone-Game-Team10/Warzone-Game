CARD_SMOKE_SRCS = $(filter-out src/MainDriver.cpp,$(wildcard src/*.cpp))

output: MainDriver.o MapDriver.o Map.o CardsDriver.o Cards.o Player.o PlayerDriver.o PlayerStrategies.o PlayerStrategyDriver.o Orders.o OrdersDriver.o GameEngineDriver.o GameEngine.o CommandProcessing.o CommandProcessingDriver.o LoggingObserver.o LoggingObserverDriver.o Issue28Driver.o TournamentDriver.o
	g++ MainDriver.o MapDriver.o Map.o CardsDriver.o Cards.o Player.o PlayerDriver.o PlayerStrategies.o PlayerStrategyDriver.o Orders.o OrdersDriver.o GameEngineDriver.o GameEngine.o CommandProcessing.o CommandProcessingDriver.o LoggingObserver.o LoggingObserverDriver.o Issue28Driver.o TournamentDriver.o -o warzone-tests.exe

MainDriver.o: src/MainDriver.cpp include/MapDriver.h include/CardsDriver.h include/PlayerDriver.h include/PlayerStrategyDriver.h include/OrdersDriver.h include/GameEngineDriver.h include/CommandProcessingDriver.h include/TournamentDriver.h
	g++ -std=c++20 -Iinclude -c src/MainDriver.cpp -o MainDriver.o

MapDriver.o: src/MapDriver.cpp include/Map.h
	g++ -std=c++20 -Iinclude -c src/MapDriver.cpp -o MapDriver.o

Map.o: src/Map.cpp include/Map.h
	g++ -std=c++20 -Iinclude -c src/Map.cpp -o Map.o

CardsDriver.o: src/CardsDriver.cpp include/Cards.h
	g++ -std=c++20 -Iinclude -c src/CardsDriver.cpp -o CardsDriver.o

Cards.o: src/Cards.cpp include/Cards.h
	g++ -std=c++20 -Iinclude -c src/Cards.cpp -o Cards.o

Player.o: src/Player.cpp include/Player.h include/PlayerStrategies.h
	g++ -std=c++20 -Iinclude -c src/Player.cpp -o Player.o

PlayerDriver.o: src/PlayerDriver.cpp include/Player.h
	g++ -std=c++20 -Iinclude -c src/PlayerDriver.cpp -o PlayerDriver.o

PlayerStrategies.o: src/PlayerStrategies.cpp include/PlayerStrategies.h include/Player.h
	g++ -std=c++20 -Iinclude -c src/PlayerStrategies.cpp -o PlayerStrategies.o

PlayerStrategyDriver.o: src/PlayerStrategyDriver.cpp include/PlayerStrategyDriver.h include/Player.h include/PlayerStrategies.h
	g++ -std=c++20 -Iinclude -c src/PlayerStrategyDriver.cpp -o PlayerStrategyDriver.o

Orders.o: src/Orders.cpp include/Orders.h include/Player.h
	g++ -std=c++20 -Iinclude -c src/Orders.cpp -o Orders.o

OrdersDriver.o: src/OrdersDriver.cpp include/OrdersDriver.h include/Orders.h
	g++ -std=c++20 -Iinclude -c src/OrdersDriver.cpp -o OrdersDriver.o

GameEngineDriver.o: src/GameEngineDriver.cpp include/GameEngineDriver.h include/GameEngine.h include/CommandProcessing.h include/Player.h
	g++ -std=c++20 -Iinclude -c src/GameEngineDriver.cpp -o GameEngineDriver.o

GameEngine.o: src/GameEngine.cpp include/GameEngine.h include/CommandProcessing.h include/Player.h
	g++ -std=c++20 -Iinclude -c src/GameEngine.cpp -o GameEngine.o

CommandProcessing.o: src/CommandProcessing.cpp include/CommandProcessing.h
	g++ -std=c++20 -Iinclude -c src/CommandProcessing.cpp -o CommandProcessing.o

CommandProcessingDriver.o: src/CommandProcessingDriver.cpp include/CommandProcessingDriver.h include/CommandProcessing.h include/GameEngine.h include/GameEngineDriver.h
	g++ -std=c++20 -Iinclude -c src/CommandProcessingDriver.cpp -o CommandProcessingDriver.o

LoggingObserver.o: src/LoggingObserver.cpp
	g++ -std=c++20 -Iinclude -c src/LoggingObserver.cpp -o LoggingObserver.o

LoggingObserverDriver.o: src/LoggingObserverDriver.cpp
	g++ -std=c++20 -Iinclude -c src/LoggingObserverDriver.cpp -o LoggingObserverDriver.o

Issue28Driver.o: src/Issue28Driver.cpp include/Issue28Driver.h
	g++ -std=c++20 -Iinclude -c src/Issue28Driver.cpp -o Issue28Driver.o

TournamentDriver.o: src/TournamentDriver.cpp include/TournamentDriver.h include/CommandProcessing.h include/GameEngine.h include/LoggingObserver.h
	g++ -std=c++20 -Iinclude -c src/TournamentDriver.cpp -o TournamentDriver.o

run: output
	./warzone-tests.exe all

run-engine: output
	./warzone-tests.exe gameengine

run-playerstrategy: output
	./warzone-tests.exe playerstrategy

card-smoke.exe: tests/CardIntegrationSmokeTest.cpp $(CARD_SMOKE_SRCS)
	g++ -std=c++20 -Wall -Wextra -Iinclude tests/CardIntegrationSmokeTest.cpp $(CARD_SMOKE_SRCS) -o card-smoke.exe

run-card-smoke: card-smoke.exe
	./card-smoke.exe

run-startup: output
	./warzone-tests.exe startup

run-tournament: output
	./warzone-tests.exe tournament

clean:
	del /Q *.o warzone-tests.exe card-smoke.exe 2>NUL

clear: 
	rm -f *.o warzone-tests.exe card-smoke.exe

.PHONY: output run run-engine run-playerstrategy run-card-smoke run-startup run-tournament clean clear
