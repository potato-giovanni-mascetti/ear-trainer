#include "games/QuizGame.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include <algorithm>


QuizGame::QuizGame(AudioManager* audio, const char* const* options, int cnt)
    : m_rng(std::random_device{}())
{

    this->m_state = GameState::On_Select_Game_Options;

    this->m_options = options;

    this->m_audio = audio;

    this->m_num_options_for_game = cnt;
    this->m_option_selected_for_game = new bool[m_num_options_for_game];
    this->m_user_allowed_to_guess_option = new bool[m_num_options_for_game];

    resetGame();
}


void QuizGame::playNotes(std::vector<int> notes) {
    if (this->m_audio == nullptr) {
        return;
    }

    for (int note : notes) {
        m_audio->playNote(note);
    }

}

void QuizGame::onUpdate() {

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGui::Begin("Interval Selection", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    switch (this->m_state) {

    case GameState::On_Select_Game_Options:
        displayGameOptions();
        break;

    case GameState::On_In_Game:
        displayInGame();
        break;

    case GameState::On_Finished_Game:
        displayFinishGame();
        break;
    }
    ImGui::End();
}


bool QuizGame::isEveryOptionSelected() {
    for (int i = 0; i < this->m_num_options_for_game; i++) {
        if (m_option_selected_for_game[i] == false)
            return false;
    }
    return true;
}

bool QuizGame::isAnyOptionSelected() {
    for (int i = 0; i < this->m_num_options_for_game; i++) {
        if (m_option_selected_for_game[i])
            return true;
    }
    return false;
}

void QuizGame::displayGameOptions() {

    bool all_intervals_selected = isEveryOptionSelected();

    if (all_intervals_selected) {
        if (ImGui::Button("Deselect All"))  
            memset(this->m_option_selected_for_game, false, sizeof(bool) * this->m_num_options_for_game);
    }
    else {
        if (ImGui::Button("Select All"))
            memset(this->m_option_selected_for_game, true, sizeof(bool) * this->m_num_options_for_game);
    }


    for (int i = 0; i < this->m_num_options_for_game; i++) {
        
        ImGui::Checkbox(this->m_options[i], &this->m_option_selected_for_game[i]);
    }

    static int num_questions_display_val = 10;
    ImGui::TextUnformatted("Number of questions");
    ImGui::SetNextItemWidth(500.0f);
    ImGui::InputInt("##number of questions", &num_questions_display_val);
    if (num_questions_display_val < 1)
        num_questions_display_val = 1;


    bool no_intervals_selected = !isAnyOptionSelected() || (num_questions_display_val <= 0);

    ImGui::BeginDisabled(no_intervals_selected);
    if (ImGui::Button("Start")) {

        this->m_total_questions = num_questions_display_val;

        for (int i = 0; i < this->m_num_options_for_game; i++) {
           
            if (m_option_selected_for_game[i])
                this->m_allowed_options.push_back(i);
        }

        
        this->m_state = GameState::On_In_Game;

        goToNextQuestion();
    }

    ImGui::EndDisabled();

    if (no_intervals_selected)
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Must select at least one interval");
}


void QuizGame::displayInGame() {

    ImGui::Text("%d of %d", this->m_current_question_num, m_total_questions);

    if (ImGui::Button("Play Again")) {
        ;
        playNotes(this->m_current_question->playQuestion());
    }
    ImGui::NewLine();


    for (int i = 0; i < this->m_allowed_options.size(); i++) {

        bool temp = m_user_allowed_to_guess_option[this->m_allowed_options[i]];

        ImGui::BeginDisabled(!temp);
        if (ImGui::Button(m_options[this->m_allowed_options[i]])) {

          
            if (this->m_current_question->m_correct_answer == m_options[this->m_allowed_options[i]]) {

                // Only counts if right on the first try.
                if (!this->m_current_question_had_wrong_guess)
                    this->m_total_question_correct += 1;
                //correct guess - check if game is done
                if (this->m_current_question_num >= this->m_total_questions) {

                    
                    this->m_state = GameState::On_Finished_Game;
                }
                else {
                    goToNextQuestion();
                }
            }
            else {
                //wrong guess
                m_user_allowed_to_guess_option[m_allowed_options[i]] = false;
                this->m_current_question_had_wrong_guess = true;

            }
        }
        ImGui::EndDisabled();
    }

    ImGui::NewLine();
    if (ImGui::Button("Done")) {
        
        this->m_state = GameState::On_Finished_Game;
    }
}



void QuizGame::displayFinishGame() {

    ImGui::Text("%d out of %d correct!", this->m_total_question_correct, this->m_current_question_num);

    if (ImGui::Button("restart")) {

        this->m_state = GameState::On_Select_Game_Options;
        resetGame();

    }
}


// Picks the next answer at random from the selected options, weighted by how
// long ago each was last the answer (weight = questions since + 1). The answer
// just asked has weight 1, so a repeat is possible but unlikely, and options
// that haven't come up for a while grow steadily more likely. Unlike plain
// random picks, answers don't cluster; unlike dealing a shuffled deck, the
// order can't be worked out.
int QuizGame::pickNextOption() {

    std::vector<int> weights;
    weights.reserve(this->m_allowed_options.size());
    for (int option : this->m_allowed_options)
        weights.push_back(this->m_questions_since_asked[option] + 1);

    std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
    int chosen = this->m_allowed_options[pick(this->m_rng)];

    for (int option : this->m_allowed_options)
        this->m_questions_since_asked[option]++;
    this->m_questions_since_asked[chosen] = 0;

    return chosen;
}

void QuizGame::goToNextQuestion() {

    this->m_current_question_num++;

    // Generate the next question, with an answer picked at random from the
    // options selected for this game. Start is disabled when none are selected.
    if (this->m_allowed_options.empty())
        return;
    int option = pickNextOption();

    // Random root note in the middle octave: C4 (middle C, MIDI 60) to B4 (71).
    std::uniform_int_distribution<int> root_dist(60, 71);
    int root_midi = root_dist(this->m_rng);

    // reset() deletes the previous question before taking the new one.
    this->m_current_question.reset(generateQuestion(this->m_options[option], root_midi));
    playNotes(this->m_current_question->playQuestion());

    
    
    memset(m_user_allowed_to_guess_option, true, sizeof(bool) * this->m_num_options_for_game);
    this->m_current_question_had_wrong_guess = false;
}




void QuizGame::resetGame() {
   

    this->m_total_question_correct = 0;


    this->m_current_question_num = 0;
    this->m_total_questions = -1;


    m_allowed_options.clear();

    // Free the last question of the finished game.
    m_current_question.reset();

    // Every option starts equally likely.
    m_questions_since_asked.assign(this->m_num_options_for_game, 0);

    memset(this->m_option_selected_for_game, true, sizeof(bool) * this->m_num_options_for_game);


}
