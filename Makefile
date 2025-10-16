VENV = .venv
VENV_PYTHON3 = $(VENV)/bin/python3

ADMIN ?= valentin.ogrezeanu:8a0364f76d3e
PROGRAM ?= ./client
A ?= --debug -i --admin "$(ADMIN)"

CC = gcc
CFLAGS = -Wall -I.

CLIENT_OBJS = client.c request.c helper.c buffer.c parson.c
CLIENT_BIN = client

all: venv deps $(CLIENT_BIN)

venv: $(VENV_PYTHON3)
$(VENV_PYTHON3):
	python3 -m venv "$(VENV)"

deps: venv
	$(VENV_PYTHON3) -m pip install -r requirements.txt

$(CLIENT_BIN): $(CLIENT_OBJS)
	$(CC) -o $(CLIENT_BIN) $(CLIENT_OBJS) $(CFLAGS)

run: $(CLIENT_BIN)
	$(VENV_PYTHON3) checker.py $(PROGRAM) $(A)

clean:
	rm -f *.o $(CLIENT_BIN)
# CC      = gcc
# CFLAGS  = -Wall -I.

# SRC     = client.c request.c helper.c buffer.c parson.c
# BIN     = client

# all: $(BIN)

# $(BIN): $(SRC)
# 	$(CC) $(CFLAGS) $(SRC) -o $(BIN)

# run: $(BIN)
# 	./$(BIN) -i

# clean:
# 	rm -f $(BIN)

# .PHONY: all run clean