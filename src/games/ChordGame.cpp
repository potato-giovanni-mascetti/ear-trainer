#include "games/ChordGame.h"

#include <string>
#include <vector>


constexpr const char* const chord_qualities[] = {
	"Major", "Minor" ,"Diminished", "Augmented"
};

std::vector<int> gen_for_quality(std::string q) {
	if (q == "Major")
		return {0,4,7};
	if (q == "Minor")
		return {0,3,7};
	if (q == "Diminished")
		return { 0,3,6 };
	if (q == "Augmented")
		return { 0,4,8 };
	return {};
}

struct ChordQuestion : public QuizQuestion {
	std::vector<int> playQuestion() const override {

		std::vector<int> d = gen_for_quality(this->m_correct_answer);

		for (int i = 0; i < d.size(); i++) {
			d[i] += this->m_root_midi;
		}

		return  d;
	}
};

ChordGame::ChordGame(AudioManager* audio, ResultsStore* results) : QuizGame(audio, results, GameIds::CHORD, chord_qualities, 4){

}

QuizQuestion* ChordGame::generateQuestion(std::string option, int root_midi) const {
	ChordQuestion* q = new ChordQuestion();
	q->m_correct_answer = option;
	q->m_root_midi = root_midi;
	return q;
}
