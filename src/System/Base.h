#pragma once

#include <memory>
#include <chrono>
#include "Simulation/SimulationClock.h"

namespace Ogre{
    class Root;
    class SceneNode;
    class SceneManager;
    class Camera;
}

namespace AV {
    class Window;
    class TestModeManager;
#ifdef DEBUG_SERVER
    class DebugServer;
#endif
    class Event;
    class ScriptingStateManager;
    class ScriptPluginManager;
    class ThreadManager;
    class EntityManager;
    class PhysicsManager;
    class MeshVisualiser;
    class ScriptWorkerManager;
    class PhysicsBodyDestructor;
    class GuiManager;
    class GuiInputProcessor;
    class ScriptManager;
    class AnimationManager;
    class InputManager;
    class InputRouter;
    class AudioManager;
    class DataStore;
#ifdef ENABLE_ADMOB
    class AdManager;
#endif
#ifdef ENABLE_MICROTRANSACTIONS
    class PurchaseManager;
#endif

    class Base{
    public:
        Base();
        /**
         Dependency injection constructor. For use only in tests.
         */
        Base(std::shared_ptr<Window>& window);
        ~Base();

        /**
         Update the base. This will update all the various subsystems.
         */
        void update();

        /**
         @return
         True if the base is running and false if not.
         */
        bool isOpen();

        /**
         @return
         The process exit code requested by the engine. Non-zero indicates a fatal
         startup or runtime error.
         */
        int getExitCode() const;

        /**
         Shutdown Base and all its subsystems.
         */
        void shutdown();

        #ifdef TEST_MODE
            bool testEventReceiver(const Event &e);
        #endif

        SimulationClock& simulationClock() { return mSimulationClock; }
        void pauseSimulation(const std::string& reason);
        bool resumeSimulation(double speed);

        void setNodeDefragmentation(bool enabled);
        void defragmentNodes();

        bool systemEventReceiver(const Event &e);

    protected:
        /**
         Initialise Base and all its subsystems.
         */
        void _initialise();

    private:
        void _updateNodeDefragmentation();
        bool _renderFrame(float timeSinceLastFrame);

        std::shared_ptr<Window> _window;
        //std::shared_ptr<Ogre::Root> _root;
        Ogre::Root* _root;
        #ifdef TEST_MODE
            std::shared_ptr<TestModeManager> mTestModeManager;
        #endif
        #ifdef DEBUG_SERVER
            std::shared_ptr<DebugServer> mDebugServer;
        #endif
        std::shared_ptr<ScriptingStateManager> mScriptingStateManager;
        std::shared_ptr<ScriptPluginManager> mScriptPluginManager;
        std::shared_ptr<PhysicsBodyDestructor> mBodyDestructor;
        std::shared_ptr<ThreadManager> mThreadManager;
        std::shared_ptr<EntityManager> mEntityManager;
        std::shared_ptr<PhysicsManager> mPhysicsManager;
        #ifdef DEBUGGING_TOOLS
            std::shared_ptr<MeshVisualiser> mMeshVisualiser;
        #endif
        std::shared_ptr<ScriptWorkerManager> mScriptWorkerManager;
        std::shared_ptr<GuiManager> mGuiManager;
        std::shared_ptr<GuiInputProcessor> mGuiInputProcessor;
        std::shared_ptr<ScriptManager> mScriptManager;
        std::shared_ptr<AnimationManager> mAnimationManager;
        std::shared_ptr<InputManager> mInputManager;
        std::shared_ptr<InputRouter> mInputRouter;
        std::shared_ptr<AudioManager> mAudioManager;
        std::unique_ptr<DataStore> mDataStore;
        #ifdef ENABLE_ADMOB
            std::unique_ptr<AdManager> mAdManager;
        #endif
        #ifdef ENABLE_MICROTRANSACTIONS
            std::unique_ptr<PurchaseManager> mPurchaseManager;
        #endif
        Ogre::SceneManager* _sceneManager;
        Ogre::Camera* camera;

        SimulationClock mSimulationClock;
        std::chrono::steady_clock::time_point mLastUpdate = std::chrono::steady_clock::now();

        double mAverageFrameSeconds = 0;
        int mPreviousRenderCount = 0;
        //A tick has run since Ogre last updated the scene graph, which only rendering does.
        bool mSceneGraphStale = false;
        bool mNodeDefragmentation = true;

        bool open = true;
        int mExitCode = 0;
        bool mInBackground = false;

        /**
         Runs the process of setting up ogre.

         This process is abstracted depending on the platform.
         */
        void _setupOgre();

    public:
        std::shared_ptr<Window> getWindow() const { return _window; }
    };
}
