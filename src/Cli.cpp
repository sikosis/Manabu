// SPDX-License-Identifier: MIT
#include "Deck.h"

#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>

using manabu::Card;
using manabu::Deck;

namespace {

void Usage(std::ostream& out) {
	out << "Manabu v" MANABU_VERSION "\n"
		<< "Usage:\n"
		<< "  manabu-cli study FILE [PILE] [--reverse]\n"
		<< "  manabu-cli list FILE\n"
		<< "  manabu-cli new FILE NAME\n"
		<< "  manabu-cli rename FILE NAME\n"
		<< "  manabu-cli add FILE FRONT BACK [EXAMPLE]\n"
		<< "  manabu-cli edit FILE CARD_NUMBER FRONT BACK [EXAMPLE]\n";
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Study(Deck& deck, int pile, bool reversed) {
	const auto indices = deck.Pile(pile);
	std::cout << deck.Name() << " — pile " << pile << " (" << indices.size() << " cards)\n";
	for (auto index : indices) {
		const auto card = deck.Cards()[index];
		const auto& prompt = reversed ? card.back : card.front;
		const auto& expected = reversed ? card.front : card.back;
		std::cout << "\n" << prompt << "\nAnswer (/quit to stop): " << std::flush;
		std::string answer;
		if (!std::getline(std::cin, answer) || answer == "/quit")
			return;
		const bool correct = deck.Answer(index, answer, reversed);
		if (correct)
			std::cout << "Correct.";
		else
			std::cout << "Incorrect. Answer: " << expected << '.';
		std::cout << " Pile " << deck.Cards()[index].pile << ".\n";
		if (!card.example.empty())
			std::cout << "Example: " << card.example << '\n';
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::size_t CardIndex(std::string_view text, const Deck& deck) {
	std::size_t number = 0;
	const auto result = std::from_chars(text.data(), text.data() + text.size(), number);
	if (result.ec != std::errc() || result.ptr != text.data() + text.size() || number == 0
		|| number > deck.Cards().size())
		throw std::runtime_error("Choose a card number shown by list.");
	return number - 1;
}
//---------------------------------------------------------------------------------------------------------------------------------//


int Run(int argc, char** argv) {
	const std::string_view command = argc > 1 ? argv[1] : "--help";
	if (command == "--help" || command == "-h") {
		Usage(std::cout);
		return 0;
	}
	if (command == "--version") {
		std::cout << "v" MANABU_VERSION "\n";
		return 0;
	}
	if (argc < 3) {
		Usage(std::cerr);
		return 2;
	}

	Deck deck(argv[2]);
	if (command == "new" && argc == 4) {
		deck.Create(argv[3]);
	} else if (command == "rename" && argc == 4) {
		deck.Load();
		deck.Rename(argv[3]);
	} else if (command == "add" && (argc == 5 || argc == 6)) {
		deck.Load();
		deck.Add({"", argv[3], argv[4], argc == 6 ? argv[5] : ""});
	} else if (command == "edit" && (argc == 6 || argc == 7)) {
		deck.Load();
		const auto index = CardIndex(argv[3], deck);
		deck.Edit(index, {"", argv[4], argv[5], argc == 7 ? argv[6] : deck.Cards()[index].example});
	} else if (command == "list" && argc == 3) {
		deck.Load();
		std::cout << deck.Name() << '\n';
		for (std::size_t index = 0; index < deck.Cards().size(); ++index) {
			const auto& card = deck.Cards()[index];
			std::cout << index + 1 << " [pile " << card.pile << "] " << card.front
				<< " → " << card.back << '\n';
		}
	} else if (command == "study" && argc <= 5) {
		int pile = manabu::kPileCount;
		bool reversed = false;
		if (argc > 3 && std::string_view(argv[3]) != "--reverse")
			pile = manabu::ParsePile(argv[3]);
		else if (argc > 3)
			reversed = true;
		if (argc == 5) {
			if (reversed || std::string_view(argv[4]) != "--reverse") {
				Usage(std::cerr);
				return 2;
			}
			reversed = true;
		}
		deck.Load();
		Study(deck, pile, reversed);
	} else {
		Usage(std::cerr);
		return 2;
	}
	return 0;
}
//---------------------------------------------------------------------------------------------------------------------------------//


}

int main(int argc, char** argv) {
	try {
		return Run(argc, argv);
	} catch (const std::exception& error) {
		std::cerr << "manabu-cli: " << error.what() << '\n';
		return 1;
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


