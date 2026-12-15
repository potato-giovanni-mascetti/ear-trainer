#pragma once

#include <vector>
#include <string>
#include <random>
#include <memory>

#include "AudioManager.h"
#include "EarTrainerWindow.h"



struct QuizQuestion {

	virtual ~QuizQuestion() = default;

	virtual std::vector<int> playQuestion() const = 0;

	std::string m_correct_answer;
	int m_root_midi = 60;
};


class QuizGame : public EarTrainerWindow {

public:

	QuizGame(AudioManager* audio, const char* const* options, int options_count);


	virtual QuizQuestion* generateQuestion(std::string option, int root_midi) const = 0;


	//called every frame
	void onUpdate();

	// EarTrainerWindow: every quiz game draws itself the same way.
	void onWindowUpdate() override { onUpdate(); }

private:

	enum class GameState {
		On_Select_Game_Options,
		On_In_Game,
		On_Finished_Game
	};

	
	void displayGameOptions();
	void displayInGame();
	void displayFinishGame();

	void goToNextQuestion();

	bool isEveryOptionSelected();
	bool isAnyOptionSelected();


	void playNotes(std::vector<int> notes);

	void resetGame();
	
	const char* const* m_options;

	GameState m_state;

	int m_current_question_num;
	int m_total_questions;
	int m_total_question_correct;

	// True once a wrong answer has been given for the current question: it
	// then no longer counts as correct, even when answered right afterwards.
	bool m_current_question_had_wrong_guess = false;

	std::vector<int> m_allowed_options;
	

	// Owns the question generateQuestion() returned: freed automatically when
	// it's replaced by the next question, on reset, and with the game.
	std::unique_ptr<QuizQuestion> m_current_question;


	bool* m_option_selected_for_game;
	bool* m_user_allowed_to_guess_option;

	int m_num_options_for_game;

	AudioManager* m_audio;

	// Picks each question's answer from the options selected for the game.
	std::mt19937 m_rng;

	// For each option (indexed like m_options): questions asked since it was
	// last the answer. Weights the random pick in pickNextOption().
	std::vector<int> m_questions_since_asked;

	int pickNextOption();

};