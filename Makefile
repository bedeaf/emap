CXX      ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++20
PREFIX   ?= /usr/local

emap: emap.cpp
	$(CXX) $(CXXFLAGS) -o $@ emap.cpp

install: emap
	install -Dm755 emap $(DESTDIR)$(PREFIX)/bin/emap
	install -Dm755 emap-wall $(DESTDIR)$(PREFIX)/bin/emap-wall

clean:
	rm -f emap

.PHONY: install clean
