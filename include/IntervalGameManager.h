#pragma once

#include <vector>

#include "AudioManager.h"



class IntervalGameManager {

public:

	IntervalGameManager(AudioManager* audio);


	//called every frame
	void onUpdate();

private:

	enum class GameState {
		On_Select_Game_Options,
		On_In_Game,
		On_Finished_Game
	};

	enum Interval {
		Unison = 0,
		MinorSecond = 1,
		MajorSecond = 2,
		MinorThird = 3,
		MajorThird = 4,
		PerfectFourth = 5,
		Tritone = 6,
		PerfectFifth = 7,
		MinorSixth = 8,
		MajorSixth = 9,
		MinorSeventh = 10,
		MajorSeventh = 11,
		Octave = 12,

	};

	struct IntervalQuestion {
		Interval m_correct_interval;
		std::vector<Interval> m_wrong_guesses;
		int starting_midi_note;
	};

	struct GameStats {
		int total_correct;
	};


	void displayGameOptions();
	void displayInGame();
	void displayFinishGame();

	void generateGameData();
	void goToNextQuestion();

	bool isEveryIntervalSelected();
	bool isAnyIntervalSelected();

	void resetGame();
	void playNoteForCurrentQuestion();

	void calculateGameStats();


	GameState m_state;

	int m_current_question_index;
	int m_total_questions;

	bool allowed_intervals[13] = { false };


	std::vector<Interval> m_allowed_intervals;

	bool m_user_allowed_to_guess_interval[13];

	std::vector<IntervalQuestion> m_questions;

	GameStats m_stats;
	

	AudioManager* m_audio;

	
};