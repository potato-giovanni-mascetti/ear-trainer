#pragma once

#include <memory>
#include <unordered_map>
#include <typeindex>



class EarTrainerWindow {
public:
	
	virtual void onWindowUpdate() = 0;

	virtual ~EarTrainerWindow() = default;
};


class MainWindowManager {
    

public:
    template <typename T, typename... Args>
    void switchTo(Args&&... args) {
        auto key = std::type_index(typeid(T));
        if (!screens.contains(key)) {
            screens[key] = std::make_unique<T>(std::forward<Args>(args)...);
        }
        current = screens[key].get();
    }

    void render() {
        if (current) {
            current->onWindowUpdate();
        }
    }

   

private:
    std::unordered_map<std::type_index, std::unique_ptr<EarTrainerWindow>> screens;
    EarTrainerWindow* current = nullptr;
};