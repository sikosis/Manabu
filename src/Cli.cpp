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
		<< "  manabu-cli edit FILE CARD_NUMBER FRONT BACK [EXAMPLE]\n"
		<< "  manabu-cli image FILE CARD_NUMBER front|back PATH\n";
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Study(Deck& deck, int pile, bool reversed) {
	const auto indices = deck.Pile(pile);
	std::cout << deck.Name() << " — pile " << pile << " (" << indices.size() << " cards)\n";
	for (auto index : indices) {
		const auto card = deck.Cards()[index];
		const auto& prompt = reversed ? card.back : card.front;
		const auto& expected = reversed ? card.front : card.back;
		const auto& promptImage = reversed ? card.backImage : card.frontImage;
		const auto& answerImage = reversed ? card.frontImage : card.backImage;
		std::cout << "\n" << prompt << '\n';
		if (!promptImage.empty())
			std::cout << "Prompt image: " << promptImage << '\n';
		const bool imageOnly = expected.find_first_not_of(" \t\r\n") == std::string::npos;
		if (imageOnly)
			std::cout << "Answer image: " << answerImage << '\n';
		std::cout << (imageOnly ? "Correct? [y/n] (/quit to stop): " : "Answer (/quit to stop): ")
			<< std::flush;
		std::string answer;
		if (!std::getline(std::cin, answer) || answer == "/quit")
			return;
		bool correct;
		if (imageOnly) {
			while (answer != "y" && answer != "n") {
				std::cout << "Enter y, n or /quit: " << std::flush;
				if (!std::getline(std::cin, answer) || answer == "/quit")
					return;
			}
			correct = answer == "y";
			deck.Grade(index, correct);
		} else {
			correct = deck.Answer(index, answer, reversed);
			if (!answerImage.empty())
				std::cout << "Answer image: " << answerImage << '\n';
		}
		if (correct)
			std::cout << "Correct.";
		else if (imageOnly)
			std::cout << "Incorrect.";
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
		auto card = deck.Cards()[index];
		card.front = argv[4];
		card.back = argv[5];
		if (argc == 7)
			card.example = argv[6];
		deck.Edit(index, card);
	} else if (command == "image" && argc == 6) {
		const std::string_view side = argv[4];
		if (side != "front" && side != "back")
			throw std::runtime_error("Choose front or back.");
		deck.Load();
		const auto index = CardIndex(argv[3], deck);
		auto card = deck.Cards()[index];
		(side == "front" ? card.frontImage : card.backImage) = argv[5];
		deck.Edit(index, card);
	} else if (command == "list" && argc == 3) {
		deck.Load();
		std::cout << deck.Name() << '\n';
		for (std::size_t index = 0; index < deck.Cards().size(); ++index) {
			const auto& card = deck.Cards()[index];
			std::cout << index + 1 << " [pile " << card.pile << "] " << card.front
				<< " → " << card.back;
			if (!card.frontImage.empty())
				std::cout << " [front image: " << card.frontImage << ']';
			if (!card.backImage.empty())
				std::cout << " [back image: " << card.backImage << ']';
			std::cout << '\n';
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


