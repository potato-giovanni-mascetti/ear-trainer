#include <random>

#include "IntervalGameManager.h"


#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 


constexpr const char* const intervals[] = {
    "Unison", "Minor Second", "Major Second", "Minor Third", "Major Third", "Perfect Fourth", "Tritone", "Perfect Fifth", "Minor Sixth", "Major Sixth", "Minor Seventh", "Major Seventh", "Octave"
};


bool IntervalGameManager::isEveryIntervalSelected() {
    for (int i = 0; i < 13; i++) {
        if (!allowed_intervals[i])
            return false;
    }
    return true;
}

bool IntervalGameManager::isAnyIntervalSelected() {
   
    for (int i = 0; i < 13; i++) {
        if (allowed_intervals[i])
            return true;
    }
    return false;
}


IntervalGameManager::IntervalGameManager(AudioManager* audio) {

    this->m_state = GameState::On_Select_Game_Options;

    this->m_audio = audio;

    resetGame();
}




void IntervalGameManager::onUpdate() {

    ImGui::Begin("Interval Selection");
    switch (this->m_state) {

    case GameState::On_Select_Game_Options:
        displayGameOptions();
        break;

    case GameState::On_In_Game:
        displayInGame();
        break;

    case IntervalGameManager::GameState::On_Finished_Game:
        displayFinishGame();
        break;
    }
    ImGui::End();
}

void IntervalGameManager::displayGameOptions() {
    
    bool all_intervals_selected = isEveryIntervalSelected();

    if (all_intervals_selected) {
        if (ImGui::Button("Deselect All")) 
            memset(allowed_intervals, false, sizeof(bool) * 13);
        
    }
    else {
        if (ImGui::Button("Select All")) 
            memset(allowed_intervals, true, sizeof(bool) * 13);
    }


    for (int i = 0; i < 13; i++) {
        ImGui::Checkbox(intervals[i], allowed_intervals + i);
    }

    static int num_questions_display_val = 10;
    ImGui::InputInt("number of questions", &num_questions_display_val);

   
    ImGui::BeginDisabled(!isAnyIntervalSelected() || (num_questions_display_val <= 0));

    if (ImGui::Button("Start")) {

        this->m_total_questions = num_questions_display_val;
        
        for (int i = 0; i < 13; i++) {
            if (allowed_intervals[i])
                this->m_allowed_intervals.push_back(static_cast<Interval>(i));
        }

        generateGameData();
        this->m_state = IntervalGameManager::GameState::On_In_Game;
        
        goToNextQuestion();
    }

    ImGui::EndDisabled();
}


void IntervalGameManager::displayInGame() {
    
    ImGui::Text("%d of %d", this->m_current_question_index + 1, m_total_questions);

    if (ImGui::Button("Play Again")) {
        playNoteForCurrentQuestion();
    }

    for (int i = 0; i < this->m_allowed_intervals.size(); i++) {

        bool temp = m_user_allowed_to_guess_interval[this->m_allowed_intervals[i]];

        ImGui::BeginDisabled(!temp);
        if (ImGui::Button(intervals[this->m_allowed_intervals[i]])) {

            auto& current_question  =this->m_questions[this->m_current_question_index];
            
            if (current_question.m_correct_interval == this->m_allowed_intervals[i]) {
                //correct guess - check if game is done
                if (this->m_current_question_index + 1 >= this->m_total_questions) {

                    calculateGameStats();
                    this->m_state = IntervalGameManager::GameState::On_Finished_Game;
                }
                else {
                    goToNextQuestion();
                }
            }
            else {
                //wrong guess
                m_user_allowed_to_guess_interval[m_allowed_intervals[i]] = false;
                current_question.m_wrong_guesses.push_back(static_cast<Interval>(m_allowed_intervals[i]));

            }
        }
        ImGui::EndDisabled();
    }
}


void IntervalGameManager::generateGameData() {

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist(0, (int)m_allowed_intervals.size() - 1);

    std::uniform_int_distribution<int> start_note_dist(60, 71);
    
    for (int i = 0; i < this->m_total_questions; i++) {
        
        IntervalGameManager::IntervalQuestion q;
        q.m_correct_interval = m_allowed_intervals[dist(gen)];
        q.starting_midi_note = start_note_dist(gen);
        this->m_questions.push_back(q);
  
    }
    
}

void IntervalGameManager::displayFinishGame() {

    ImGui::Text("%d out of %d correct!", this->m_stats.total_correct, this->m_total_questions);

    if (ImGui::Button("restart")) {

        this->m_state = GameState::On_Select_Game_Options;
        resetGame();
   
    }
}


void IntervalGameManager::goToNextQuestion() {

    this->m_current_question_index++;
    playNoteForCurrentQuestion();

    memset(m_user_allowed_to_guess_interval, true, sizeof(bool) * 13);
}


void IntervalGameManager::playNoteForCurrentQuestion() {

    int lower_note = this->m_questions[this->m_current_question_index].starting_midi_note;
    int upper_note = lower_note + this->m_questions[this->m_current_question_index].m_correct_interval;

    m_audio->playNote(lower_note);
    m_audio->playNote(upper_note);
}


void IntervalGameManager::resetGame() {
    this->m_stats.total_correct = 0;
     
    this->m_current_question_index = -1;
    this->m_total_questions = -1;

    memset(this->allowed_intervals, false, sizeof(bool) * 13);
    
    m_allowed_intervals.clear();

    memset(this->m_user_allowed_to_guess_interval, true, sizeof(bool) * 13);

    this->m_questions.clear();

    m_stats = IntervalGameManager::GameStats();
}


void IntervalGameManager::calculateGameStats() {
    int correct = 0;
    for (int j = 0; j < this->m_questions.size(); j++) {
        if (this->m_questions[j].m_wrong_guesses.empty())
            correct++;
    }

    this->m_stats.total_correct = correct;
}