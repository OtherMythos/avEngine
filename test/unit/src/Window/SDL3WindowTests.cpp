#include "gtest/gtest.h"
#include "gmock/gmock.h"

#include "Window/SDL3Window/SDL3Window.h"
#include <memory>
#include "Logger/Log.h"

class MockSDL3Window : public AV::SDL3Window{
public:
    MOCK_METHOD0(isOpen, bool());
    MOCK_METHOD0(close, bool());
    MOCK_METHOD2(_handleKey, void(const SDL_KeyboardEvent& key, bool pressed));

    void handleEvent(SDL_Event &event) { _handleEvent(event); };
    void handleKey(const SDL_KeyboardEvent& key, bool pressed) { _handleKey(key, pressed); };
};

class testSDL3Window : public AV::SDL3Window{
public:
    void testSetOpen(bool val) {_open = val; };
};

TEST(SDL3WindowTests, closeReturnsFalseIfWindowNotOpen){
//    std::unique_ptr<AV::SDL3Window> window(new AV::SDL3Window());
//
//    bool result = window->close();
//    EXPECT_EQ(result, false);
}

TEST(SDL3WindowTests, checkOpenReturnsFalseIfOpen){
//    testSDL3Window window;
//    window.testSetOpen(true);
//
//    bool val = window.open();
//    ASSERT_EQ(val, false);
}

TEST(SDL3WindowTests, quitEventCausesClose){
//    MockSDL3Window window;
//    EXPECT_CALL(window, close())
//    .Times(testing::AtLeast(1));
//
//    SDL_Event event;
//    event.type = SDL_EVENT_QUIT;
//    window.handleEvent(event);
//
}

TEST(SDL3WindowTests, keyPressedEventCausesHandleKey){
//    MockSDL3Window window;
//
//    SDL_Event event;
//    SDL_KeyboardEvent kevent;
//    event.type = SDL_EVENT_KEY_DOWN;
//    kevent.type = SDL_EVENT_KEY_DOWN;
//    kevent.repeat = 0;
//    event.key = kevent;
//
//    window.handleEvent(event);
}
