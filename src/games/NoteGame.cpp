#include "games/NoteGame.h"

#include <string>
#include <vector>


constexpr const char* const notes[] = {
	"C", "C#\\Db" ,"D", "D#\\Eb" ,"E","F", "F#\\Gb", "G", "G#\\Ab" ,"A", "A#\\Bb", "B"
};



// MIDI note number of a note name from notes[] ("C" to "B") in the middle
// octave, the one starting at middle C (C4 = 60). -1 if the name is unknown.
int convertNotetoMidi(const std::string& note_name) {
	constexpr int MIDDLE_C = 60;
	for (int i = 0; i < 12; i++) {
		if (note_name == notes[i])
			return MIDDLE_C + i;
	}
	return -1;
}

struct NoteQuestion : public QuizQuestion {
	std::vector<int> playQuestion() const override {
		int n = convertNotetoMidi(this->m_correct_answer);
		if (n < 0)
			return {};
		return {n};
	}


};


NoteGame::NoteGame(AudioManager* audio, ResultsStore* results) : QuizGame(audio, results, GameIds::NOTE, notes, 12) {

}


QuizQuestion* NoteGame::generateQuestion(std::string option, int root_midi) const  {
	// The answer is the note itself, so the random root isn't used: the note
	// played comes from the note name (in the middle octave).
	(void)root_midi;
	NoteQuestion* q = new NoteQuestion();
	q->m_correct_answer = option;
	return q;
}
