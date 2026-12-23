#pragma once

#include "Window/Window.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#include "OgreString.h"
#include "Input/InputPrerequisites.h"
#include "SDL3InputMapper.h"
#include "Window/GuiInputProcessor.h"

namespace AV {
    class InputManager;
    class InputRouter;
    class GuiManager;

    class SDL3Window : public Window{
    public:
        SDL3Window();
        virtual ~SDL3Window();

        /**
        updates the window.

         @remarks
         This includes window event handling as well as window updates.
        */
        void update() override;

        /**
         Creates and opens the window.

         @return
         True if the creation of the window was successful and false if not.
         */
        bool open(InputManager* inputMan, GuiInputProcessor* guiInputProcessor, InputRouter* inputRouter) override;

        /**
        Initialise any subsystems necessary. This method will be called early in engine setup, prior to the script setup function.

         @returns Success or failure boolean.
        */
        bool initialise() override;

        /**
         Closes the window.

         @return
         Returns true if the window closed successfully, false if not.

         @remarks
         Destroys the SDL window in the process.
         */
        bool close() override;

        bool isOpen() override;
        bool isInitialised() override;

        /**
         Get the handle of this window from sdl.

         @return
         The handle if the window can be queried successfully. 0 if not.
         */
        Ogre::String getHandle();
        /**
         Get a pointer to the X11 display and window, in the layout Ogre's "SDL2x11" window parameter expects.
         It stays valid for as long as this window does.
         */
        Ogre::String getX11Handle();
        /**
         Setup any platform specific Ogre features.
         */
        void extraOgreSetup();

        /**
         Inject the sdl window with an ogre window.
         */
        void injectOgreWindow(Ogre::Window *window) override;

        Window::ScreenSafeInsets getScreenSafeAreaInsets() const;

        void showCursor(bool show) override;
        void grabCursor(bool capture) override;
        void warpMouseInWindow(int x, int y) override;

        int getActualWidth() const override;
        int getActualHeight() const override;

        void setPosition(int x, int y) override;
        int getPositionX() const override;
        int getPositionY() const override;
        int getWindowDisplayIndex() override;

        static int getNumDisplays();
        /**
         Get the bounds of a display, in the same coordinates as window positions and sizes.

         @return
         False if there is no display with that index.
         */
        static bool getDisplayBounds(int index, SDL_Rect* outRect);

        bool setFullscreen(FullscreenMode fullscreen) override;

        bool setBorderless(bool enable) override;

        void setSize(int width, int height) override;

        void setTitle(const std::string& title) override;

        bool showMessageBox(const MessageBoxData& msgData, int* pressedButton) override;

        void setSystemCursor(SystemCursor cursor) override;

        void rumbleInputDevice(InputDeviceId device, float lowFreqStrength, float highFreqStrength, uint32 rumbleTimeMs) override;

    #ifdef TARGET_ANDROID
        bool isRenderSurfaceAvailable() const override { return !mAndroidSurfaceLost; }
        void notifyRenderSurfaceLost() override;
    #endif

    protected:
        SDL_Window* _SDLWindow;
        struct ControllerEntry{
            SDL_Gamepad* controller;
            SDL_JoystickID joystickId;
        };
        ControllerEntry mOpenGameControllers[MAX_INPUT_DEVICES];

        SDL3InputMapper inputMapper;
        GuiInputProcessor* mGuiInputProcessor;
        InputManager* mInputManager;
        InputRouter* mInputRouter;

        //Will be true when the user has selected some sort of text input and regular keyboard input is disabled as a result of it.
        bool isKeyboardInputEnabled = false;

        /**
         Polls the SDL events for the window.
         */
        void _pollForEvents();

        /**
         Process a single event.

         @param event
         The event to process.
         */
        void _handleEvent(SDL_Event &event);
        static bool SDLCALL _handleAppEvents(void *userdata, SDL_Event *event);
        void _handleBasicWindowEvent(const SDL_WindowEvent& event);

        /**
         Update a single key event for either pressed or released.

         @param key
         The keycode in question.

         @param pressed
         Whether it was released or not.
         */
        void _handleKey(const SDL_KeyboardEvent& key, bool pressed);

        void _handleMouseButton(int button, bool pressed);
        void _handleMouseMotion(float x, float y);

        void _handleControllerAxis(const SDL_Event& e);
        void _handleControllerButton(const SDL_Event& e);
        void _handleDeviceChange(const SDL_Event& e);

        /**
        Add a controller device.
        This function was separated from the handle device change as it seems that windows is a bit flaky about registering the new controllers on startup.
        Instead I have to run this in a loop rather than wait for the events.
        It should only be called as part of the add controller sdl event procedure.
        */
        void _addController(SDL_JoystickID joystick);

    #ifdef TARGET_ANDROID
        /**
         Android destroys the native window whenever the app leaves the foreground. The Vulkan
         swapchain has to let go of it then, and be handed the new one when the app returns.
         */
        void _releaseAndroidSurface();
        void _restoreAndroidSurface();
        bool mAndroidSurfaceLost = false;
        bool mAndroidInBackground = false;
    #endif
        InputDeviceId _getDeviceForJoystick(SDL_JoystickID joystick) const;

        InputMapper* getInputMapper() override{
            return &inputMapper;
        }

        /**
        Resize the window and the ogre window based off a resize event.

        @param event
        An SDL_EVENT_WINDOW_RESIZED event. The argument needs to be this exact event type otherwise the function will return.
        */
        void _resizeWindow(SDL_Event &event);

        void _destroySystemCursors();
        void _setupSystemCursors();

    private:
        struct X11Handles{
            void* display;
            unsigned long window;
        };
        X11Handles mX11Handles;

        bool mResetInputsAtFrameEnd;

        static const int NUM_SYSTEM_CURSORS = 12;
        SDL_Cursor* mSystemCursors[NUM_SYSTEM_CURSORS];

        void _setSize(int width, int height);
        bool _applyFullscreen(FullscreenMode fullscreen);

        SDL_Point _getPosition() const;

        //How many SDL coordinates make up one of the engine's.
        float _getCoordinateScale() const;
        static float _getDisplayCoordinateScale(SDL_DisplayID display);
    };
}
