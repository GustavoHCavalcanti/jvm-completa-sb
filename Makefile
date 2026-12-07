CXX = g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Iinclude
SOURCES = src/main.cpp src/classfile.cpp src/viewer.cpp src/vm.cpp src/instructions.cpp src/natives.cpp
OBJECTS = $(SOURCES:.cpp=.o)
TARGET = jvm

# No Windows (MinGW) o g++ gera .exe; -static deixa o .exe rodar fora do terminal do MSYS2.
ifneq (,$(findstring mingw,$(shell $(CXX) -dumpmachine)))
TARGET = jvm.exe
LDFLAGS += -static
endif

.PHONY: all clean test cppcheck sanitize site

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(OBJECTS) $(LDFLAGS) -o $@

src/%.o: src/%.cpp include/classfile.hpp include/runtime.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) jvm jvm.exe
	rm -rf build site

# leitor-exibidor e interpretador (precisa de Python 3 e de um JDK para comparar com o java)
test: $(TARGET)
	sh tests/scripts/run.sh
	bash tests/scripts/compare.sh

# análise estática e dinâmica escolhidas na disciplina
cppcheck:
	cppcheck --language=c++ --std=c++11 --enable=warning,performance,portability -Iinclude src

sanitize: CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
sanitize: clean all

site:
	doxygen Doxyfile
