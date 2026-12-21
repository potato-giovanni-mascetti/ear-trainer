#include "games/IntervalGame.h"

#include <string>
#include <vector>


struct IntervalQuestion : public QuizQuestion {

	std::vector<int> playQuestion() const override {
		std::vector<int> notes;
		int diff = convert_interval_string_to_diff(this->m_correct_answer);
		notes.push_back(this->m_root_midi);
		notes.push_back(this->m_root_midi + diff);
		return notes;
	}

private:

	int convert_interval_string_to_diff(std::string interval) const;

};



constexpr const char* const intervals[] = {
    "Unison", "Minor Second", "Major Second", "Minor Third", "Major Third", "Perfect Fourth", "Tritone", "Perfect Fifth", "Minor Sixth", "Major Sixth", "Minor Seventh", "Major Seventh", "Octave"
};

int IntervalQuestion::convert_interval_string_to_diff(std::string interval) const {
	for (int i = 0; i < 13; i++) {
		if (interval == intervals[i])
			return i;
	}
	return 0;
}



QuizQuestion* IntervalGame::generateQuestion(std::string option, int root_midi) const {
    IntervalQuestion* q = new IntervalQuestion();
    q->m_correct_answer = option;
    q->m_root_midi = root_midi;

    return q;
}

IntervalGame::IntervalGame(AudioManager* audio, ResultsStore* results)
    : QuizGame(audio, results, GameIds::INTERVAL, intervals, 13)
{
}
