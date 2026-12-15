#pragma once

#include <string>

#include "AudioManager.h"
#include "games/QuizGame.h"


class ChordGame : public QuizGame {

public:

	ChordGame(AudioManager* audio);

	QuizQuestion* generateQuestion(std::string option, int root_midi) const override;
};
