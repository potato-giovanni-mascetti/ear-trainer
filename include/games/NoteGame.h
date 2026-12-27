#pragma once

#include <string>

#include "audio/AudioManager.h"
#include "games/QuizGame.h"


class NoteGame : public QuizGame {

public:

	NoteGame(AudioManager* audio, ResultsStore* results);

	QuizQuestion* generateQuestion(std::string option, int root_midi) const override;
};
