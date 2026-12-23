#include "SDL3Window.h"

#include "Logger/Log.h"
#include "System/SystemSetup/SystemSettings.h"
#include "OgreWindow.h"
#include "OgreStringConverter.h"

#include "Event/Events/SystemEvent.h"
#include "Event/EventDispatcher.h"

#include <OgreWindowEventUtilities.h>

#include "System/BaseSingleton.h"
#include "Gui/GuiManager.h"

#include <algorithm>
#include <iostream>
#include <vector>
#include <SDL3/SDL.h>

#include "Input/InputManager.h"
#include "Input/InputRouter.h"

#include "System/Base.h"

#ifdef __APPLE__
    #include "MacOS/MacOSUtils.h"
#endif

#ifdef TARGET_ANDROID
    #include "Windowing/Android/OgreVulkanAndroidWindow.h"
    #include "OgreVulkanRenderSystem.h"
    #include "OgreVulkanDevice.h"
    #include "OgreRoot.h"
#endif


namespace AV {

    #if defined(TARGET_ANDROID)
        static const int COORD_MODIFIER = 2;
    #else
        static const int COORD_MODIFIER = 1;
    #endif

    SDL3Window::SDL3Window()
        : _SDLWindow(nullptr),
          mX11Handles{nullptr, 0},
          mResetInputsAtFrameEnd(false) {

        _open = false;
        _initialised = false;

        const int linked = SDL_GetVersion();
        AV_INFO("Built against SDL version {}.{}.{}", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);
        AV_INFO("Linking against SDL version {}.{}.{}", SDL_VERSIONNUM_MAJOR(linked), SDL_VERSIONNUM_MINOR(linked), SDL_VERSIONNUM_MICRO(linked));

        for(int i = 0; i < MAX_INPUT_DEVICES; i++){
            mOpenGameControllers[i] = {nullptr, 0};
        }
    }

    SDL3Window::~SDL3Window(){

    }

    void SDL3Window::update(){
        mInputManager->setMouseWheel(0);

        bool shouldTextInput = mInputRouter->shouldTextInputEnable();
        if(shouldTextInput && !isKeyboardInputEnabled){
            isKeyboardInputEnabled = true;
            SDL_StartTextInput(_SDLWindow);
            AV_INFO("Enabling text input");
        }
        else if(!shouldTextInput && isKeyboardInputEnabled){
            isKeyboardInputEnabled = false;
            SDL_StopTextInput(_SDLWindow);
            AV_INFO("Disabling text input");
        }

        Ogre::WindowEventUtilities::messagePump();

        #ifdef TARGET_ANDROID
            if(mAndroidSurfaceLost && !mAndroidInBackground) _restoreAndroidSurface();
        #endif
        SDL_PumpEvents();

        _pollForEvents();

        if(mResetInputsAtFrameEnd){
            //Calling setFullscreen from a button press would wipe sdl events,
            //meaning mouse the mouse button was always down.
            mInputRouter->cancelAllInput();
            mResetInputsAtFrameEnd = false;
        }
    }

    bool SDL3Window::_applyFullscreen(FullscreenMode fullscreen){
        //A null mode means borderless at the desktop resolution.
        SDL_DisplayMode mode;
        const SDL_DisplayMode* targetMode = nullptr;
        if(fullscreen == FullscreenMode::FULLSCREEN){
            int w, h;
            SDL_GetWindowSize(_SDLWindow, &w, &h);
            if(SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(_SDLWindow), w, h, 0.0f, true, &mode)){
                targetMode = &mode;
            }else{
                AV_WARN("No exclusive fullscreen mode fits {}x{}, using borderless fullscreen: {}", w, h, SDL_GetError());
            }
        }

        if(fullscreen != FullscreenMode::WINDOWED && !SDL_SetWindowFullscreenMode(_SDLWindow, targetMode)) return false;
        if(!SDL_SetWindowFullscreen(_SDLWindow, fullscreen != FullscreenMode::WINDOWED)) return false;

        //Window changes are asynchronous, so wait for the size to settle before anything reads it.
        SDL_SyncWindow(_SDLWindow);
        return true;
    }

    bool SDL3Window::initialise(){
        if(isInitialised()){
            return false;
        }

        #if (defined(__linux__) || defined(__FreeBSD__)) && !defined(TARGET_ANDROID)
            //Ogre is handed X11 handles, but SDL prefers Wayland wherever the compositor supports it.
            //SDL_VIDEO_DRIVER in the environment still takes priority over this.
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11");
        #endif
        if(!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC | SDL_INIT_GAMEPAD)){
            AV_CRITICAL("SDL failed to initialise: {}", SDL_GetError());
            return false;
        }

        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

        _initialised = true;

        return true;
    }

    bool SDL3Window::open(InputManager* inputMan, GuiInputProcessor* guiManager, InputRouter* inputRouter){
        mGuiInputProcessor = guiManager;
        mInputRouter = inputRouter;
        if(isOpen() || !isInitialised()){
            //If the window is already open don't open it again.
            return false;
        }

        SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
        if(SystemSettings::isWindowResizable()){
            flags |= SDL_WINDOW_RESIZABLE;
        }

        #if defined(TARGET_APPLE_IPHONE) || defined(TARGET_ANDROID)
            flags |= SDL_WINDOW_FULLSCREEN;
            SDL_SetEventFilter(_handleAppEvents, this);

            SDL_Rect rec;
            SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &rec);

            SystemSettings::setDefaultWidth(rec.w);
            SystemSettings::setDefaultHeight(rec.h);
        #endif

        _width = SystemSettings::getDefaultWindowWidth();
        _height = SystemSettings::getDefaultWindowHeight();

        _currentTitle = getDefaultWindowName();

        const float scale = _getDisplayCoordinateScale(SDL_GetPrimaryDisplay());
        _SDLWindow = SDL_CreateWindow(_currentTitle.c_str(), (int)(_width * scale), (int)(_height * scale), flags);
        if(!_SDLWindow){
            AV_CRITICAL("SDL failed to create a window: {}", SDL_GetError());
            return false;
        }

        #if !defined(TARGET_APPLE_IPHONE) && !defined(TARGET_ANDROID)
        if(SystemSettings::getDefaultFullscreenMode() != FullscreenMode::WINDOWED){
            _applyFullscreen(SystemSettings::getDefaultFullscreenMode());

            int w, h;
            SDL_GetWindowSizeInPixels(_SDLWindow, &w, &h);
            SystemSettings::setDefaultWidth(w);
            SystemSettings::setDefaultHeight(h);
            _width = SystemSettings::getDefaultWindowWidth();
            _height = SystemSettings::getDefaultWindowHeight();
        }
        #endif

        #ifdef TARGET_APPLE_IPHONE
            //I found this was needed to get SDL to process touch events.
            SDL_Renderer* renderer = SDL_CreateRenderer(_SDLWindow, nullptr);
            SDL_RenderClear(renderer);
            SDL_RenderPresent(renderer);
            SDL_DestroyRenderer(renderer);
        #endif

        _open = true;
        inputMapper.initialise(inputMan);
        if(SystemSettings::getUseDefaultActionSet()) inputMapper.setupMap();
        mInputManager = inputMan;

        SDL_StopTextInput(_SDLWindow); //Turn this off by default.
        isKeyboardInputEnabled = false;

        _setupSystemCursors();

        return true;
    }

    bool SDL3Window::close(){
        if(!isOpen()){
            return false;
        }

        for(int i = 0; i < MAX_INPUT_DEVICES; i++){
            if(!mOpenGameControllers[i].controller) continue;
            SDL_CloseGamepad(mOpenGameControllers[i].controller);
        }

        _open = false;
        //The Ogre window should've already been destroyed by shutdown of Ogre root.
        //_ogreWindow->destroy();

        _destroySystemCursors();

        SDL_DestroyWindow(_SDLWindow);
        SDL_Quit();

        return true;
    }

    bool SDL3Window::setFullscreen(FullscreenMode fullscreen){
        #if defined(TARGET_APPLE_IPHONE) || defined(TARGET_ANDROID)
            //Mobile is always fullscreen.
            return true;
        #endif

        bool result = _applyFullscreen(fullscreen);

        //Reset all inputs when switching to fullscreen.
        mResetInputsAtFrameEnd = true;

        return result;
    }

    bool SDL3Window::setBorderless(bool borderless){
        #if defined(TARGET_APPLE_IPHONE) || defined(TARGET_ANDROID)
            //Mobile cannot have borderless set.
            return false;
        #endif

        _borderless = borderless;

        SDL_SetWindowBordered(_SDLWindow, !borderless);

        return true;
    }

    void SDL3Window::_setSize(int width, int height){
        if (_ogreWindow) {
#ifdef _WIN32
            _ogreWindow->windowMovedOrResized();
#else
            _ogreWindow->requestResolution(width, height);
#endif
        }

        const float scale = _getCoordinateScale();
        const int newWidth = (int)SDL_lroundf(width / scale) / COORD_MODIFIER;
        const int newHeight = (int)SDL_lroundf(height / scale) / COORD_MODIFIER;
        //SDL also sends a resize event for sizes the engine set itself, so only announce real changes.
        if(newWidth == _width && newHeight == _height) return;
        _width = newWidth;
        _height = newHeight;

        mGuiInputProcessor->processWindowResize(_width, _height);

        SystemEventWindowResize e;
        e.width = _width;
        e.height = _height;

        EventDispatcher::transmitEvent(EventType::System, e);
    }
    void SDL3Window::setSize(int width, int height){
        const float scale = _getCoordinateScale();
        const int targetWidth = (int)SDL_lroundf(width * scale);
        const int targetHeight = (int)SDL_lroundf(height * scale);
        SDL_SetWindowSize(_SDLWindow, targetWidth, targetHeight);
        SDL_SyncWindow(_SDLWindow);
        _setSize(targetWidth, targetHeight);
    }

    static std::vector<SDL_DisplayID> _getDisplays(){
        int count = 0;
        SDL_DisplayID* ids = SDL_GetDisplays(&count);
        std::vector<SDL_DisplayID> displays(ids, ids + count);
        SDL_free(ids);
        return displays;
    }

    int SDL3Window::getNumDisplays(){
        return static_cast<int>(_getDisplays().size());
    }

    bool SDL3Window::getDisplayBounds(int index, SDL_Rect* outRect){
        const std::vector<SDL_DisplayID> displays = _getDisplays();
        if(index < 0 || index >= static_cast<int>(displays.size())) return false;
        if(!SDL_GetDisplayBounds(displays[index], outRect)) return false;

        const float scale = _getDisplayCoordinateScale(displays[index]);
        outRect->w = (int)SDL_lroundf(outRect->w / scale);
        outRect->h = (int)SDL_lroundf(outRect->h / scale);
        return true;
    }

    int SDL3Window::getWindowDisplayIndex(){
        const std::vector<SDL_DisplayID> displays = _getDisplays();
        const auto it = std::find(displays.begin(), displays.end(), SDL_GetDisplayForWindow(_SDLWindow));

        return it == displays.end() ? -1 : static_cast<int>(it - displays.begin());
    }

    float SDL3Window::_getDisplayCoordinateScale(SDL_DisplayID display){
        #ifdef _WIN32
            //The engine works in points, but SDL's coordinates are pixels on Windows.
            const float scale = SDL_GetDisplayContentScale(display);
            return scale > 0.0f ? scale : 1.0f;
        #else
            return 1.0f;
        #endif
    }

    float SDL3Window::_getCoordinateScale() const{
        return _getDisplayCoordinateScale(SDL_GetDisplayForWindow(_SDLWindow));
    }

    void SDL3Window::_handleBasicWindowEvent(const SDL_WindowEvent& event){
        SystemEvent* e;

        switch(event.type){
            case SDL_EVENT_WINDOW_MINIMIZED: e = new SystemEventWindowMinimized(); break;
            case SDL_EVENT_WINDOW_MAXIMIZED: e = new SystemEventWindowMaximised(); break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED: e = new SystemEventWindowFocusGained(); break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:{
                //Nothing further arrives for whatever was held when focus went
                //away, so revoke it rather than leaving it stuck down.
                mInputRouter->cancelAllInput();
                e = new SystemEventWindowFocusLost();
                break;
            }
            case SDL_EVENT_WINDOW_SHOWN: e = new SystemEventWindowShown(); break;
            case SDL_EVENT_WINDOW_HIDDEN: e = new SystemEventWindowHidden(); break;
            case SDL_EVENT_WINDOW_RESTORED: e = new SystemEventWindowRestored(); break;
            case SDL_EVENT_WINDOW_EXPOSED: e = new SystemEventWindowExposed(); break;
            default:{
                //This function should not be called unless one of the above events occurs.
                assert(false);
            }
        }

        EventDispatcher::transmitEvent(EventType::System, *e);
        delete e;
    }

    bool SDLCALL SDL3Window::_handleAppEvents(void *userdata, SDL_Event *event){
        switch (event->type)
        {
        case SDL_EVENT_TERMINATING:{
            /* Terminate the app.
               Shut everything down before returning from this function.
            */
            SystemEventApplicationTerminating e;
            EventDispatcher::transmitEvent(EventType::System, e);

            Base* base = BaseSingleton::getBase();
            base->shutdown();
            return false;
        }
        case SDL_EVENT_LOW_MEMORY:
            /* You will get this when your app is paused and iOS wants more memory.
               Release as much memory as possible.
            */
            {
                SystemEventApplicationLowMemory e;
                EventDispatcher::transmitEvent(EventType::System, e);
            }
            return false;
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
            #ifdef TARGET_ANDROID
                //Lifecycle events reach the filter on the engine's own thread, before SDL blocks it.
                static_cast<SDL3Window*>(userdata)->mAndroidInBackground = true;
                static_cast<SDL3Window*>(userdata)->_releaseAndroidSurface();
            #endif
            /* Prepare your app to go into the background.  Stop loops, etc.
               This gets called when the user hits the home button, or gets a call.
            */
            {
                SystemEventApplicationWillEnterBackground e;
                EventDispatcher::transmitEvent(EventType::System, e);
            }
            return false;
        case SDL_EVENT_DID_ENTER_BACKGROUND:
            /* This will get called if the user accepted whatever sent your app to the background.
               If the user got a phone call and canceled it, you'll instead get an    SDL_EVENT_DID_ENTER_FOREGROUND event and restart your loops.
               When you get this, you have 5 seconds to save all your state or the app will be terminated.
               Your app is NOT active at this point.
            */
            {
                SystemEventApplicationDidEnterBackground e;
                EventDispatcher::transmitEvent(EventType::System, e);
            }
            return false;
        case SDL_EVENT_WILL_ENTER_FOREGROUND:
           /* This call happens when your app is coming back to the foreground.
               Restore all your state here.
           */
            {
                SystemEventApplicationWillEnterForeground e;
                EventDispatcher::transmitEvent(EventType::System, e);
            }
            return false;
        case SDL_EVENT_DID_ENTER_FOREGROUND:
            #ifdef TARGET_ANDROID
                static_cast<SDL3Window*>(userdata)->mAndroidInBackground = false;
                static_cast<SDL3Window*>(userdata)->_restoreAndroidSurface();
            #endif
            /* Restart your loops here.
               Your app is interactive and getting CPU again.
            */
            {
                SystemEventApplicationDidEnterForeground e;
                EventDispatcher::transmitEvent(EventType::System, e);
            }
            return false;
        default:
            /* No special processing, add it to the event queue */
            return true;
        }
    }

    void SDL3Window::_pollForEvents(){
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            _handleEvent(event);
        }
    }

    void SDL3Window::_handleEvent(SDL_Event &event){
        switch(event.type){
            case SDL_EVENT_QUIT:
                //close();
                wantsToClose = true;
                break;
            case SDL_EVENT_WINDOW_RESIZED:
                _resizeWindow(event);
                break;
            #ifdef _WIN32
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:{
                //The size in points depends on the display scale, even if the pixel size stays the same.
                int w, h;
                SDL_GetWindowSize(_SDLWindow, &w, &h);
                _setSize(w, h);
                break;
            }
            #endif
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
            case SDL_EVENT_WINDOW_FOCUS_LOST:
            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_HIDDEN:
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_EXPOSED:
                _handleBasicWindowEvent(event.window);
                break;
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
                if(!event.key.repeat)
                    _handleKey(event.key, event.type == SDL_EVENT_KEY_DOWN);
                break;

            case SDL_EVENT_TEXT_INPUT:{
                mInputRouter->injectTextInput(event.text.text);
                break;
            }
            case SDL_EVENT_TEXT_EDITING:{
                mInputRouter->injectTextEdit(event.edit.text, event.edit.start, event.edit.length);
                break;
            }
            case SDL_EVENT_MOUSE_MOTION:{
                const float scale = _getCoordinateScale() * COORD_MODIFIER;
                _handleMouseMotion(event.motion.x / scale, event.motion.y / scale);
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                _handleMouseButton((int)event.button.button, event.button.down);
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                //Whole ticks only. Trackpads also send events for fractions of one.
                mInputRouter->injectMouseWheel(0.0f, (float)event.wheel.integer_y);
                break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:{
                _handleControllerAxis(event);
                break;
            }
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            case SDL_EVENT_GAMEPAD_BUTTON_UP:{
                _handleControllerButton(event);
                break;
            }
            case SDL_EVENT_GAMEPAD_ADDED:
            case SDL_EVENT_GAMEPAD_REMOVED:{
                _handleDeviceChange(event);
                break;
            }
            case SDL_EVENT_FINGER_DOWN:{
                mInputManager->notifyTouchBegan(event.tfinger.fingerID, event.tfinger.x, event.tfinger.y);
                bool guiIntersected = mInputManager->getMouseGuiIntersected();

                SystemEventInputTouchBegan e;
                e.fingerId = event.tfinger.fingerID;
                e.guiIntersected = guiIntersected;
                EventDispatcher::transmitEvent(EventType::System, e);
                break;
            }
            case SDL_EVENT_FINGER_UP:{
                SystemEventInputTouchEnded e;
                e.fingerId = event.tfinger.fingerID;
                EventDispatcher::transmitEvent(EventType::System, e);

                //Remove it after Squirrel has had a time to process the removal.
                mInputManager->notifyTouchEnded(event.tfinger.fingerID);
                break;
            }
            case SDL_EVENT_FINGER_MOTION:{
                mInputManager->notifyTouchMotion(event.tfinger.fingerID, event.tfinger.x, event.tfinger.y);

                SystemEventInputTouchMotion e;
                e.fingerId = event.tfinger.fingerID;
                EventDispatcher::transmitEvent(EventType::System, e);
                break;
            }
        }
    }

#ifdef TARGET_ANDROID
    void SDL3Window::notifyRenderSurfaceLost(){
        _releaseAndroidSurface();
    }

    void SDL3Window::_releaseAndroidSurface(){
        if(mAndroidSurfaceLost) return;
        mAndroidSurfaceLost = true;
        Ogre::VulkanAndroidWindow* window = dynamic_cast<Ogre::VulkanAndroidWindow*>(_ogreWindow);
        if(!window) return;
        //A frame which threw part way through presenting leaves the window queued for a swap.
        //Ogre would present it again on the next frame, after the swapchain has been rebuilt.
        Ogre::VulkanRenderSystem* renderSystem = static_cast<Ogre::VulkanRenderSystem*>(Ogre::Root::getSingleton().getRenderSystem());
        Ogre::FastArray<Ogre::VulkanWindowSwapChainBased*>& pendingSwap = renderSystem->getVulkanDevice()->mGraphicsQueue.mWindowsPendingSwap;
        pendingSwap.erase(std::remove(pendingSwap.begin(), pendingSwap.end(), window), pendingSwap.end());
        window->setNativeWindow(nullptr);
        AV_INFO("Released the render surface.");
    }

    void SDL3Window::_restoreAndroidSurface(){
        if(!mAndroidSurfaceLost) return;
        //SDL clears this while there's no surface, and sets it again once Android has made the new one.
        ANativeWindow* nativeWindow = static_cast<ANativeWindow*>(
            SDL_GetPointerProperty(SDL_GetWindowProperties(_SDLWindow), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr));
        if(!nativeWindow) return;
        Ogre::VulkanAndroidWindow* window = dynamic_cast<Ogre::VulkanAndroidWindow*>(_ogreWindow);
        if(window) window->setNativeWindow(nativeWindow);
        mAndroidSurfaceLost = false;
        AV_INFO("Restored the render surface.");
    }
#endif

    void SDL3Window::injectOgreWindow(Ogre::Window *window){
        _ogreWindow = window;
        window->requestResolution(_width, _height);
    }

    Ogre::String SDL3Window::getX11Handle(){
        const SDL_PropertiesID props = SDL_GetWindowProperties(_SDLWindow);
        mX11Handles.display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
        mX11Handles.window = (unsigned long)SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        if(!mX11Handles.display){
            AV_CRITICAL("The window has no X11 display. SDL is using the '{}' video driver.", SDL_GetCurrentVideoDriver());
            return "0";
        }

        return Ogre::StringConverter::toString((uintptr_t)&mX11Handles);
    }

    void SDL3Window::extraOgreSetup(){
        #ifdef TARGET_APPLE_IPHONE
        AssignViewToSDLWindow(_SDLWindow, _ogreWindow);
        #endif
    }

    Window::ScreenSafeInsets SDL3Window::getScreenSafeAreaInsets() const{
        Window::ScreenSafeInsets insets;
        memset(&insets, 0, sizeof(Window::ScreenSafeInsets));

        #ifdef TARGET_APPLE_IPHONE
        NativeScreenSafeInsets screenInsets = GetScreenSafeAreaInsets(_SDLWindow);
        insets.left = screenInsets.left;
        insets.right = screenInsets.right;
        insets.top = screenInsets.top;
        insets.bottom = screenInsets.bottom;
        #endif

        return insets;
    }

    Ogre::String SDL3Window::getHandle(){
        const SDL_PropertiesID props = SDL_GetWindowProperties(_SDLWindow);
        uintptr_t handle = 0;

        #ifdef __APPLE__
            handle = WindowContentViewHandle(_SDLWindow);
        #elif defined(TARGET_ANDROID)
            handle = (uintptr_t)SDL_GetPointerProperty(props, SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
        #elif defined(__linux__) || defined(__FreeBSD__)
            handle = (uintptr_t)SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        #elif _WIN32
            handle = (uintptr_t)SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        #endif

        if(!handle){
            AV_CRITICAL("SDL failed to provide the native window handle: {}", SDL_GetError());
            assert(false);
        }
        return Ogre::StringConverter::toString(handle);
    }

    void SDL3Window::warpMouseInWindow(int x, int y){
        const float scale = _getCoordinateScale();
        SDL_WarpMouseInWindow(_SDLWindow, x * scale, y * scale);

        int w, h;
        SDL_GetWindowSizeInPixels(_SDLWindow, &w, &h);
        float actualWidth = (float)w / (float)_width;
        float actualHeight = (float)h / (float)_height;

        mInputManager->setActualMouseX(x * actualWidth);
        mInputManager->setActualMouseY(y * actualHeight);

        mInputManager->setMouseX(x);
        mInputManager->setMouseY(y);
    }

    int SDL3Window::getActualWidth() const{
        int w, h;
        SDL_GetWindowSizeInPixels(_SDLWindow, &w, &h);
        float actualWidth = (float)w / (float)_width;

        return _width * actualWidth;
    }

    int SDL3Window::getActualHeight() const{
        int w, h;
        SDL_GetWindowSizeInPixels(_SDLWindow, &w, &h);
        float actualHeight = (float)h / (float)_height;

        return _height * actualHeight;
    }

    void SDL3Window::grabCursor(bool capture){
        SDL_SetWindowRelativeMouseMode(_SDLWindow, capture);
    }

    void SDL3Window::showCursor(bool show){
        if(show) SDL_ShowCursor();
        else SDL_HideCursor();
    }

    void SDL3Window::setTitle(const std::string& title){
        Window::setTitle(title);
        SDL_SetWindowTitle(_SDLWindow, _currentTitle.c_str());
    }

    bool SDL3Window::showMessageBox(const MessageBoxData& msgData, int* pressedButton){
        SDL_MessageBoxData data = {};
        data.message = msgData.message.c_str();
        data.title = msgData.title.c_str();
        data.numbuttons = static_cast<int>(msgData.buttons.size());
        data.window = _SDLWindow;

        //Convert abstracted flags to sdl flags.
        SDL_MessageBoxFlags sdlFlags = 0;
        if(msgData.flags & MESSAGEBOX_ERROR) sdlFlags |= SDL_MESSAGEBOX_ERROR;
        if(msgData.flags & MESSAGEBOX_WARNING) sdlFlags |= SDL_MESSAGEBOX_WARNING;
        if(msgData.flags & MESSAGEBOX_INFORMATION) sdlFlags |= SDL_MESSAGEBOX_INFORMATION;
        if(msgData.flags & MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT) sdlFlags |= SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
        if(msgData.flags & MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT) sdlFlags |= SDL_MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT;
        data.flags = sdlFlags;

        std::vector<SDL_MessageBoxButtonData> buttons;
        for(int i = 0; i < data.numbuttons; i++){
            buttons.push_back({0, i, msgData.buttons[i].c_str()});
        }
        data.buttons = buttons.data();

        if(buttons.empty()){
            return SDL_ShowSimpleMessageBox(sdlFlags, data.title, data.message, _SDLWindow);
        }
        return SDL_ShowMessageBox(&data, pressedButton);
    }

    void SDL3Window::_resizeWindow(SDL_Event &event){
        if(event.type != SDL_EVENT_WINDOW_RESIZED) return;

        _setSize(event.window.data1, event.window.data2);
    }

    InputDeviceId SDL3Window::_getDeviceForJoystick(SDL_JoystickID joystick) const{
        for(int i = 0; i < MAX_INPUT_DEVICES; i++){
            const ControllerEntry& entry = mOpenGameControllers[i];
            if(entry.controller && entry.joystickId == joystick) return i;
        }
        return INVALID_INPUT_DEVICE;
    }

    void SDL3Window::_handleControllerAxis(const SDL_Event& e){
        assert(e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION);

        const InputDeviceId deviceId = _getDeviceForJoystick(e.gaxis.which);
        if(deviceId == INVALID_INPUT_DEVICE) return;

        bool isTrigger = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;

        //32767 is the maximum number sdl will return for an axis.
        float normValue = float(e.gaxis.value) / 32767.0f;
        mInputRouter->injectControllerAxis(&inputMapper, deviceId, (int)e.gaxis.axis, normValue, isTrigger);
    }

    //SDL names face buttons by position, where the engine's _B_A, _B_B, _B_X and _B_Y go by the printed label.
    //The two only differ on Nintendo style controllers. Unlabelled buttons keep their position.
    static int _getLabelledButton(SDL_Gamepad* gamepad, SDL_GamepadButton button){
        switch(SDL_GetGamepadButtonLabel(gamepad, button)){
            case SDL_GAMEPAD_BUTTON_LABEL_A: return SDL_GAMEPAD_BUTTON_SOUTH;
            case SDL_GAMEPAD_BUTTON_LABEL_B: return SDL_GAMEPAD_BUTTON_EAST;
            case SDL_GAMEPAD_BUTTON_LABEL_X: return SDL_GAMEPAD_BUTTON_WEST;
            case SDL_GAMEPAD_BUTTON_LABEL_Y: return SDL_GAMEPAD_BUTTON_NORTH;
            default: return button;
        }
    }

    void SDL3Window::_handleControllerButton(const SDL_Event& e){
        assert(e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP);

        const InputDeviceId deviceId = _getDeviceForJoystick(e.gbutton.which);
        if(deviceId == INVALID_INPUT_DEVICE) return;

        const int button = _getLabelledButton(mOpenGameControllers[deviceId].controller, (SDL_GamepadButton)e.gbutton.button);
        mInputRouter->injectControllerButton(&inputMapper, deviceId, button, e.gbutton.down);
    }

    void SDL3Window::_addController(SDL_JoystickID joystick){
        //Only game controllers should appear in this function
        assert(SDL_IsGamepad(joystick));

        const char* devName = SDL_GetGamepadNameForID(joystick);
        if(!devName) devName = "Unknown device";
        InputDeviceId id = mInputManager->addInputDevice(devName);
        //If we've run out of available controllers, just don't add this new one.
        if(id == INVALID_INPUT_DEVICE) return;

        SDL_Gamepad* addDevice = SDL_OpenGamepad(joystick);
        assert(addDevice);

        mOpenGameControllers[id] = {addDevice, joystick};
    }

    void SDL3Window::_handleDeviceChange(const SDL_Event& e){
        assert(e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED);

        if(e.type == SDL_EVENT_GAMEPAD_ADDED){
            _addController(e.gdevice.which);
            return;
        }

        //Not in the list if there were already too many controllers when it was connected.
        const InputDeviceId deviceId = _getDeviceForJoystick(e.gdevice.which);
        if(deviceId == INVALID_INPUT_DEVICE) return;

        mInputManager->removeInputDevice(deviceId);

        SDL_CloseGamepad(mOpenGameControllers[deviceId].controller);
        mOpenGameControllers[deviceId] = {nullptr, 0};
    }

    void SDL3Window::_handleKey(const SDL_KeyboardEvent& key, bool pressed){
        if(key.scancode == SDL_SCANCODE_UNKNOWN || key.scancode == SDL_SCANCODE_LGUI) return;

        //The engine's own hotkeys are handled by the router's system layer, so
        //they sit above anything a plugin might register.
        mInputRouter->injectKey((int)key.scancode, (int)key.key, (int)key.mod, pressed);
    }

    void SDL3Window::_handleMouseButton(int button, bool pressed){
        int targetButton = 0;
        switch(button){
            case SDL_BUTTON_LEFT:
                targetButton = 0;
                break;
            case SDL_BUTTON_RIGHT:
                targetButton = 1;
                break;
            case SDL_BUTTON_MIDDLE:
                targetButton = 2;
                break;
        }

        mInputRouter->injectMouseButton(targetButton, pressed);
    }

    void SDL3Window::_handleMouseMotion(float x, float y){
        mInputRouter->injectMouseMove(x, y);
    }

    void SDL3Window::_setupSystemCursors(){
        static const SDL_SystemCursor cursor[NUM_SYSTEM_CURSORS] = {
            SDL_SYSTEM_CURSOR_DEFAULT,
            SDL_SYSTEM_CURSOR_TEXT,
            SDL_SYSTEM_CURSOR_WAIT,
            SDL_SYSTEM_CURSOR_CROSSHAIR,
            SDL_SYSTEM_CURSOR_PROGRESS,
            SDL_SYSTEM_CURSOR_NWSE_RESIZE,
            SDL_SYSTEM_CURSOR_NESW_RESIZE,
            SDL_SYSTEM_CURSOR_EW_RESIZE,
            SDL_SYSTEM_CURSOR_NS_RESIZE,
            SDL_SYSTEM_CURSOR_MOVE,
            SDL_SYSTEM_CURSOR_NOT_ALLOWED,
            SDL_SYSTEM_CURSOR_POINTER,
        };
        for(int i = 0; i < 8; i++){
            mSystemCursors[i] = SDL_CreateSystemCursor(cursor[i]);
            //printf(" %s\n", SDL_GetError());
        }
    }

    void SDL3Window::_destroySystemCursors(){
        for(int i = 0; i < 8; i++){
            SDL_DestroyCursor(mSystemCursors[i]);
        }
    }

    bool SDL3Window::isInitialised(){
        return _initialised;
    }

    bool SDL3Window::isOpen(){
        return _open;
    }

    void SDL3Window::setSystemCursor(SystemCursor cursor){
        size_t idx = static_cast<size_t>(cursor);
        SDL_SetCursor(mSystemCursors[idx]);
    }

    void SDL3Window::setPosition(int x, int y){
        //Positions are scaled from the origin of the display they're on.
        SDL_Rect bounds = {0, 0, 0, 0};
        const SDL_Point point = {x, y};
        const SDL_DisplayID display = SDL_GetDisplayForPoint(&point);
        SDL_GetDisplayBounds(display, &bounds);
        const float scale = _getDisplayCoordinateScale(display);
        SDL_SetWindowPosition(_SDLWindow, bounds.x + (int)SDL_lroundf((x - bounds.x) * scale), bounds.y + (int)SDL_lroundf((y - bounds.y) * scale));
        SDL_SyncWindow(_SDLWindow);
    }

    SDL_Point SDL3Window::_getPosition() const{
        SDL_Point point = {0, 0};
        SDL_Rect bounds = {0, 0, 0, 0};
        SDL_GetWindowPosition(_SDLWindow, &point.x, &point.y);
        SDL_GetDisplayBounds(SDL_GetDisplayForWindow(_SDLWindow), &bounds);
        const float scale = _getCoordinateScale();
        return {bounds.x + (int)SDL_lroundf((point.x - bounds.x) / scale), bounds.y + (int)SDL_lroundf((point.y - bounds.y) / scale)};
    }

    int SDL3Window::getPositionX() const{
        return _getPosition().x;
    }

    int SDL3Window::getPositionY() const{
        return _getPosition().y;
    }

    void SDL3Window::rumbleInputDevice(InputDeviceId device, float lowFreqStrength, float highFreqStrength, uint32 rumbleTimeMs){
        assert(device < MAX_INPUT_DEVICES);
        const ControllerEntry& e = mOpenGameControllers[device];

        uint16 low = static_cast<uint16>(lowFreqStrength * 0xFFFF);
        uint16 high = static_cast<uint16>(highFreqStrength * 0xFFFF);
        SDL_RumbleGamepad(e.controller, low, high, rumbleTimeMs);
    }

}
