CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11 -Iinclude

CXX = g++
GTEST_DIR = C:/libs/googletest/googletest
CXXFLAGS = -Wall -Wextra -Wpedantic -std=c++17 -Iinclude -isystem $(GTEST_DIR)/include
GTEST_LIBS = -L$(GTEST_DIR) -lgtest -lgtest_main -pthread

MODULES = src/validation.o src/file_handler.o src/priority_queue.o src/analysis.o src/scheduler.o src/report.o
OBJS = $(MODULES) src/main.o

ifeq ($(OS),Windows_NT)
	TARGET = scheduler_sim.exe
	TEST_TARGET = test_runner.exe
	RM = del /Q /F
	CLEAN_CMD = -$(RM) $(call FIX_PATH, src/*.o) $(TARGET) $(TEST_TARGET) *.txt 2>nul
	SIGN_TARGET = powershell -NoProfile -Command "$$c = Get-ChildItem Cert:\CurrentUser\Root | Where-Object {$$_.Subject -eq 'CN=LocalDev'}; if ($$c) { Set-AuthenticodeSignature -FilePath '.\$(TARGET)' -Certificate $$c }"
	SIGN_TEST = powershell -NoProfile -Command "$$c = Get-ChildItem Cert:\CurrentUser\Root | Where-Object {$$_.Subject -eq 'CN=LocalDev'}; if ($$c) { Set-AuthenticodeSignature -FilePath '.\$(TEST_TARGET)' -Certificate $$c }"
	RUN_CMD = cmd /c $(TARGET)
    RUN_TEST = cmd /c $(TEST_TARGET)
else
	TARGET = scheduler_sim
	TEST_TARGET = test_runner
	RM = rm -f
	CLEAN_CMD = -$(RM) src/*.o $(TARGET) $(TEST_TARGET) *.txt
	SIGN_TARGET = @true
	SIGN_TEST = @true
	RUN_CMD = cmd /c $(TARGET)
    RUN_TEST = cmd /c $(TEST_TARGET)
endif

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lm
	$(SIGN_CMD)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	$(RUN_CMD)

test: $(MODULES) tests/test_scheduler.cpp
	$(CXX) $(CXXFLAGS) $(MODULES) tests/test_scheduler.cpp -o $(TEST_TARGET) $(GTEST_LIBS) -lm
	$(SIGN_TEST)
	$(RUN_TEST)

clean:
	$(CLEAN_CMD)