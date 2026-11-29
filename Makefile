CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra
LDLIBS = -lbe

.PHONY: all check clean
all: DatasetCreator DigitRecognizer

COMMON_OBJECTS = DigitCore.o DrawingView.o

DatasetCreator: DatasetCreator.o $(COMMON_OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ -ltracker $(LDLIBS)

DigitRecognizer: DigitRecognizer.o $(COMMON_OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ -ltracker $(LDLIBS)

DatasetCreator.o DigitRecognizer.o: AppControls.h DrawingView.h DigitCore.h
DrawingView.o: DrawingView.h DigitCore.h
DigitCore.o: DigitCore.h

check: DatasetCoreTest
	./DatasetCoreTest

DatasetCoreTest: tests/DatasetCoreTest.cpp DigitCore.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -I. -o $@ $^

HaikuTest: examples/HaikuTest.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

clean:
	$(RM) DatasetCreator DigitRecognizer DatasetCoreTest HaikuTest \
	    DatasetCreator.o DigitRecognizer.o $(COMMON_OBJECTS)
