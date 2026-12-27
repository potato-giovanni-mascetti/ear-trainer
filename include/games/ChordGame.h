#pragma once

#include <string>

#include "audio/AudioManager.h"
#include "games/QuizGame.h"


class ChordGame : public QuizGame {

public:

	ChordGame(AudioManager* audio, ResultsStore* results);

	QuizQuestion* generateQuestion(std::string option, int root_midi) const override;
};
