#include "engine.h"

int main(const int argc, char** argv) {
	Engine engine(argc, argv);
	if (const auto res = engine.start(); !res) return 1;
	if (const auto res = engine.update(); !res) return 1;

	return 0;
}
