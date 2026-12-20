#pragma once

#include <string>

#include "AudioManager.h"
#include "games/QuizGame.h"


class IntervalGame : public QuizGame {

public:

	IntervalGame(AudioManager* audio, ResultsStore* results);

	QuizQuestion* generateQuestion(std::string option, int root_midi) const override;

};
