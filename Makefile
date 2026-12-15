CXX ?= c++
PKG_CONFIG ?= pkg-config
RC ?= rc
XRES ?= xres

BUILD_DIR := build
OBJECT_DIR := $(BUILD_DIR)/objects
VERSION := $(strip $(shell cat VERSION))
SYSTEM_NAME := $(shell uname -s)
XML_LIBS := $(shell $(PKG_CONFIG) --libs libxml-2.0)
ICON := resources/manabu.hvif
GUI := Manabu

CPPFLAGS += $(shell $(PKG_CONFIG) --cflags libxml-2.0) -DMANABU_VERSION='"$(VERSION)"'
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wextra

ifeq ($(SYSTEM_NAME),Haiku)
HAIKU_TARGETS := $(GUI)
endif

.DELETE_ON_ERROR:
.PHONY: all gui cli test test-cli clean
all: $(BUILD_DIR)/manabu-cli $(HAIKU_TARGETS)
gui: $(GUI)
cli: $(BUILD_DIR)/manabu-cli

$(OBJECT_DIR)/%.o: src/%.cpp VERSION
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/manabu-cli: $(OBJECT_DIR)/Cli.o $(OBJECT_DIR)/Deck.o
	$(CXX) $(LDFLAGS) -o $@ $^ $(XML_LIBS) $(LDLIBS)

$(GUI): $(OBJECT_DIR)/AboutWindow.o $(OBJECT_DIR)/App.o $(OBJECT_DIR)/Deck.o $(OBJECT_DIR)/EditorWindow.o $(BUILD_DIR)/Manabu.rsrc
	$(CXX) $(LDFLAGS) -o $@.tmp $(filter %.o,$^) $(XML_LIBS) -ltracker -ltranslation -lbe $(LDLIBS)
	$(XRES) -o $@.tmp $(BUILD_DIR)/Manabu.rsrc
	addattr -f $(ICON) -t icon BEOS:ICON $@.tmp
	mv $@.tmp $@
	mimeset -f $@

$(BUILD_DIR)/Manabu.rsrc: resources/Manabu.rdef $(ICON) VERSION
	@mkdir -p $(@D)
	sed -e 's/@MAJOR@/$(word 1,$(subst ., ,$(VERSION)))/g' \
	    -e 's/@MINOR@/$(word 2,$(subst ., ,$(VERSION)))/g' \
	    -e 's/@VERSION@/$(VERSION)/g' $< > $(BUILD_DIR)/Manabu.rdef
	cd $(BUILD_DIR) && $(RC) -o Manabu.rsrc Manabu.rdef

test-cli: $(BUILD_DIR)/manabu-cli
	sh tests/cli.sh ./$(BUILD_DIR)/manabu-cli

test: all test-cli
ifeq ($(SYSTEM_NAME),Haiku)
	$(XRES) -l $(GUI) | grep -q 'BEOS:ICON'
	$(XRES) -l $(GUI) | grep -q 'BEOS:APP_VERSION'
	listattr $(GUI) | grep -q 'BEOS:ICON'
endif

clean:
	rm -rf $(BUILD_DIR)
	rm -f $(GUI) $(GUI).tmp

-include $(OBJECT_DIR)/AboutWindow.d $(OBJECT_DIR)/App.d $(OBJECT_DIR)/Cli.d $(OBJECT_DIR)/Deck.d $(OBJECT_DIR)/EditorWindow.d
