#pragma once

#include <vector>
#include <string>
#include <random>
#include <memory>
#include <chrono>

#include "audio/AudioManager.h"
#include "EarTrainerWindow.h"
#include "ResultsStore.h"


struct QuizQuestion {

	virtual ~QuizQuestion() = default;

	virtual std::vector<int> playQuestion() const = 0;

	std::string m_correct_answer;
	int m_root_midi = 60;
};


class QuizGame : public EarTrainerWindow {

public:

	// game_id: names the game in saved results ("interval", "note", ...); keep
	// it stable, past sessions are stored under it.
	QuizGame(AudioManager* audio, ResultsStore* results, const char* game_id,
	         const char* const* options, int options_count);


	virtual QuizQuestion* generateQuestion(std::string option, int root_midi) const = 0;


	void onUpdate();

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

	void finishGame(bool completed);

	void recordFirstGuess(const std::string& guess);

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

	ResultsStore* m_results;
	const char* m_game_id;

	std::chrono::system_clock::time_point m_session_started_at;

	std::chrono::steady_clock::time_point m_question_started_at;

	bool m_current_question_recorded = false;

	std::vector<QuizAnswer> m_answers;

	std::mt19937 m_rng;

	// For each option (indexed like m_options): questions asked since it was
	// last the answer. Weights the random pick in pickNextOption().
	std::vector<int> m_questions_since_asked;

	int pickNextOption();

};