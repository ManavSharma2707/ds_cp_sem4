CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -Iinclude
TARGET   := ZomatoSearch

SRCS := main.cpp \
        src/CSVParser.cpp \
        src/Trie.cpp \
        src/KDTree.cpp \
        src/BPlusTree.cpp \
        src/SegmentTree.cpp \
        src/DSU.cpp \
        src/SearchEngine.cpp \
        src/Utils.cpp

OBJS := $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
