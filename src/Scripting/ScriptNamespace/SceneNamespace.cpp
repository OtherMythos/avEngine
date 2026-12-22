#include "SceneNamespace.h"

#include "Scene/AvScene/AvSceneFileForDataParserInterface.h"
#include "Scene/AvScene/AvSceneFileParserInterface.h"
#include "Scene/AvScene/AvSceneFileParser.h"
#include "Scene/AvScene/AvSceneInterfaceLogger.h"
#include "Scene/AvScene/AvSceneDataInserter.h"
#include "Terrain/TerrainObject.h"
#include "OgreSceneManager.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Scene/SceneNodeUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Scene/MovableObjectUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Scene/CameraUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Scene/TerrainObjectUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Scene/RayUserData.h"
#include "Scripting/ScriptNamespace/Classes/Animation/AnimationInfoUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/MeshUserData.h"

#include "System/BaseSingleton.h"
#include "System/Base.h"

#include "Scripting/ScriptObjectTypeTags.h"
#include "Scripting/ScriptNamespace/Classes/Vector3UserData.h"
#include "Scripting/ScriptNamespace/Classes/Scene/ParsedAvSceneUserData.h"
#include "Scripting/ScriptNamespace/Classes/ColourValueUserData.h"

#include "System/Util/PathUtils.h"
#include "Mesh/OgreMeshManager.h"
#include "OgreItem.h"
#include "OgreLight.h"
#include "OgreParticleSystem.h"
#include "OgreCamera.h"
#include "OgreSceneManager.h"
#include "OgreSceneNode.h"
#include "OgreParticleSystemManager.h"
#include "OgreMesh2.h"

#include "System/EngineFlags.h"
#include "OgreHlmsManager.h"
#include "OgreRoot.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Hlms/DatablockUserData.h"

namespace AV{

    Ogre::SceneManager* SceneNamespace::_scene = 0;

    MovableObjectType SceneNamespace::determineTypeFromMovableObject(const Ogre::MovableObject* obj){
        //Check the class hierarchy rather than getMovableType() to avoid the string comparison.
        if(dynamic_cast<const Ogre::Item*>(obj)) return MovableObjectType::Item;
        if(dynamic_cast<const Ogre::Light*>(obj)) return MovableObjectType::Light;
        if(dynamic_cast<const Ogre::ParticleSystem*>(obj)) return MovableObjectType::ParticleSystem;
        if(dynamic_cast<const Ogre::Camera*>(obj)) return MovableObjectType::Camera;

        //Plugins can register their own factories producing Item subclasses.
        if(dynamic_cast<const Ogre::Item*>(obj)) return MovableObjectType::Item;

        return MovableObjectType::Any;
    }

    SQInteger SceneNamespace::getRootSceneNode(HSQUIRRELVM vm){
        //TODO in future I'm going to limit the root node for scripts to be something else.
        SceneNodeUserData::sceneNodeToUserData(vm, _scene->getRootSceneNode());

        return 1;
    }

    SQInteger SceneNamespace::createItem(HSQUIRRELVM vm){
        const SQInteger size = sq_gettop(vm);
        Ogre::SceneMemoryMgrTypes targetType = Ogre::SCENE_DYNAMIC;
        if(size >= 3){
            SQInteger sceneNodeType = 0;
            sq_getinteger(vm, 3, &sceneNodeType);
            targetType = static_cast<Ogre::SceneMemoryMgrTypes>(sceneNodeType);
        }

        Ogre::HlmsDatablock* datablock = 0;
        if(size >= 4){
            if(sq_gettype(vm, 4) == OT_STRING){
                const SQChar* dbName = 0;
                sq_getstring(vm, 4, &dbName);
                datablock = Ogre::Root::getSingletonPtr()->getHlmsManager()->getDatablockNoDefault(dbName);
            }else{
                DatablockUserData::getPtrFromUserData(vm, 4, &datablock);
            }
            if(!datablock) return sq_throwerror(vm, "Expected a datablock or the name of one.");
        }

        Ogre::Item* item = 0;
        if(sq_gettype(vm, 2) == OT_STRING){
            const SQChar *meshPath;
            sq_getstring(vm, 2, &meshPath);
            WRAP_OGRE_ERROR(
                item = OgreMeshManager::createItem(_scene, meshPath, Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME, targetType, datablock);
            )
        }else if(sq_gettype(vm, 2) == OT_USERDATA){
            Ogre::MeshPtr mesh;
            MeshUserData::readMeshFromUserData(vm, 2, &mesh);
            WRAP_OGRE_ERROR(
                item = _scene->createItem(mesh, targetType, datablock);
            )
        }else{
            assert(false);
        }
        MovableObjectUserData::movableObjectToUserData(vm, (Ogre::MovableObject*)item, MovableObjectType::Item);

        return 1;
    }

    SQInteger SceneNamespace::createLight(HSQUIRRELVM vm){
        Ogre::Light* light = _scene->createLight();

        MovableObjectUserData::movableObjectToUserData(vm, (Ogre::MovableObject*)light, MovableObjectType::Light);

        return 1;
    }

    SQInteger SceneNamespace::createTerrain(HSQUIRRELVM vm){
        Ogre::MovableObject* outObject = 0;
        SCRIPT_CHECK_RESULT(MovableObjectUserData::readMovableObjectFromUserData(vm, 2, &outObject, MovableObjectType::Camera));
        Ogre::Camera* cam = dynamic_cast<Ogre::Camera*>(outObject);
        assert(cam);

        TerrainObject* t = new TerrainObject(_scene, cam);
        TerrainObjectUserData::TerrainObjectToUserData(vm, t);

        return 1;
    }

    typedef void (*RaycastCoreFunction)(HSQUIRRELVM vm, const Ogre::RaySceneQueryResult& result, const Ogre::Ray& ray);
    SQInteger _raycastTest(HSQUIRRELVM vm, RaycastCoreFunction func, Ogre::SceneManager* scene){
        if(!EngineFlags::sceneClean()){
            return sq_throwerror(vm, "Ray functions must be run when the scene is guaranteed clean.");
        }

        Ogre::Ray targetRay;
        SCRIPT_CHECK_RESULT(RayUserData::readRayFromUserData(vm, 2, &targetRay));

        Ogre::uint32 targetMask = Ogre::SceneManager::QUERY_ENTITY_DEFAULT_MASK;
        if(sq_gettop(vm) > 2){
            SQInteger val;
            ASSERT_SQ_RESULT(sq_getinteger(vm, 3, &val));
            targetMask = static_cast<Ogre::uint32>(val);
        }

        //Optimisation This could be shared so it's not re-created and destroyed each call.
        Ogre::RaySceneQuery* sceneQuery = scene->createRayQuery(targetRay, targetMask);
        const Ogre::RaySceneQueryResult& result = sceneQuery->execute();

        if(result.empty()){
            sq_pushnull(vm);
            scene->destroyQuery(sceneQuery);
            return 1;
        }

        //Call whatever function was provided to deal with the result.
        (*func)(vm, result, targetRay);

        scene->destroyQuery(sceneQuery);
        return 1;
    }

    void _testRayForObject(HSQUIRRELVM vm, const Ogre::RaySceneQueryResult& result, const Ogre::Ray& ray){
        bool pushed = false;
        int lowestIdx = -1;
        Ogre::Real lowestDistance = 1000000;
        for(int i = 0; i < result.size(); i++){
            const Ogre::RaySceneQueryResultEntry& e = result[i];
            if(e.distance <= 5) continue;
            if(e.distance < lowestDistance){
                lowestDistance = e.distance;
                lowestIdx = i;
            }
        }

        if(lowestIdx >= 0){
            Ogre::MovableObject* movable = result[lowestIdx].movable;
            assert(movable);

            MovableObjectType targetType = SceneNamespace::determineTypeFromMovableObject(movable);
            MovableObjectUserData::movableObjectToUserData(vm, movable, targetType);
        }else{
            sq_pushnull(vm);
        }
    }
    void _testRayForPosition(HSQUIRRELVM vm, const Ogre::RaySceneQueryResult& result, const Ogre::Ray& ray){
        int lowestIdx = -1;
        Ogre::Real lowestDistance = 1000000;
        for(int i = 0; i < result.size(); i++){
            const Ogre::RaySceneQueryResultEntry& e = result[i];
            if(e.distance <= 5) continue;
            if(e.distance < lowestDistance){
                lowestDistance = e.distance;
                lowestIdx = i;
            }
        }

        if(lowestIdx >= 0){
            Vector3UserData::vector3ToUserData(vm, ray.getPoint(result[lowestIdx].distance));
        }else{
            sq_pushnull(vm);
        }
    }
    SQInteger SceneNamespace::testRayForPosition(HSQUIRRELVM vm){
        return _raycastTest(vm, &_testRayForPosition, _scene);
    }

    SQInteger SceneNamespace::testRayForObject(HSQUIRRELVM vm){
        return _raycastTest(vm, &_testRayForObject, _scene);
    }

    void _testRayForObjectArray(HSQUIRRELVM vm, const Ogre::RaySceneQueryResult& result, const Ogre::Ray& ray){
        if(result.size() >= 0){
            //sq_newarray(vm, result.size());
            sq_newarray(vm, 0);
            for(int i = 0; i < result.size(); i++){
                const Ogre::RaySceneQueryResultEntry& e = result[i];
                assert(e.movable);

                MovableObjectType targetType = SceneNamespace::determineTypeFromMovableObject(e.movable);
                MovableObjectUserData::movableObjectToUserData(vm, e.movable, targetType);
                sq_arrayinsert(vm, -2, i);
            }
        }else{
            sq_pushnull(vm);
        }
    }
    SQInteger SceneNamespace::testRayForObjectArray(HSQUIRRELVM vm){
        return _raycastTest(vm, &_testRayForObjectArray, _scene);
    }

    SQInteger SceneNamespace::createParticleSystem(HSQUIRRELVM vm){
        const SQChar *particle;
        sq_getstring(vm, -1, &particle);

        Ogre::ParticleSystem* ps = 0;
        WRAP_OGRE_ERROR(
            ps = _scene->createParticleSystem(particle);
        );
        ps->setCastShadows(true);
        //Particles default to render queue 110.
        //ParticleSystemUserData::createUserDataFromPointer(vm, ps);
        MovableObjectUserData::movableObjectToUserData(vm, (Ogre::MovableObject*)ps, MovableObjectType::ParticleSystem);

        return 1;
    }

    SQInteger SceneNamespace::removeAllParticleSystemTemplates(HSQUIRRELVM vm){
        Ogre::ParticleSystemManager::getSingleton().removeAllTemplates();

        return 0;
    }

    SQInteger SceneNamespace::createCamera(HSQUIRRELVM vm){
        const SQChar *name;
        sq_getstring(vm, -1, &name);

        Ogre::Camera* camera = 0;
        try{
            camera = _scene->createCamera(name);
        }catch(Ogre::ItemIdentityException e){
            return sq_throwerror(vm, "Camera with that name already exists.");
        }
        //Ogre attaches the newly created camera to a scene node by default, so detach it.
        camera->detachFromParent();

        camera->setNearClipDistance( 0.2f );
        camera->setFarClipDistance( 1000.0f );
        camera->setAutoAspectRatio( true );

        CameraUserData::cameraToUserData(vm, camera);

        return 1;
    }

    SQInteger SceneNamespace::notifyStaticDirty(HSQUIRRELVM vm){
        CHECK_SCENE_CLEAN()
        Ogre::SceneNode* outNode;
        SCRIPT_ASSERT_RESULT(SceneNodeUserData::readSceneNodeFromUserData(vm, 2, &outNode));

        _scene->notifyStaticDirty(outNode);

        return 0;
    }

    SQInteger SceneNamespace::insertSceneFile(HSQUIRRELVM vm){
        const SQChar *filePath;
        sq_getstring(vm, 2, &filePath);

        std::string outString;
        formatResToPath(filePath, outString);

        Ogre::SceneNode* node = 0;
        SQInteger top = sq_gettop(vm);
        if(top == 3){
            SCRIPT_CHECK_RESULT(SceneNodeUserData::readSceneNodeFromUserData(vm, 3, &node));
        }else{
            node = _scene->getRootSceneNode();
        }

        AvSceneInterfaceLogger sceneInterface(_scene, node);
        bool result = false;
        WRAP_OGRE_ERROR(
            result = AVSceneFileParser::loadFile(outString, &sceneInterface);
        )
        if(!result){
            return sq_throwerror(vm, "Error parsing scene file.");
        }

        return 0;
    }

    SQInteger SceneNamespace::parseSceneFile(HSQUIRRELVM vm){
        const SQChar *filePath;
        sq_getstring(vm, 2, &filePath);

        std::string outString;
        formatResToPath(filePath, outString);

        ParsedSceneFilePtr file = std::make_shared<ParsedSceneFile>();
        AvSceneFileForDataParserInterface sceneInterface(file.get());
        bool result = false;
        WRAP_OGRE_ERROR(
            result = AVSceneFileParser::loadFile(outString, &sceneInterface);
        )
        if(!result){
            return sq_throwerror(vm, "Error parsing scene file.");
        }
        //The parser reports success for problems only the recording interface can see, such as
        //a tag claimed twice.
        if(sceneInterface.hasError()){
            return sq_throwerror(vm, sceneInterface.getError().c_str());
        }

        ParsedAvSceneUserData::sceneObjectToUserData(vm, file);

        return 1;
    }

    SQInteger SceneNamespace::insertParsedSceneFile(HSQUIRRELVM vm){
        ParsedSceneFilePtr file;
        SCRIPT_CHECK_RESULT(ParsedAvSceneUserData::readSceneObjectFromUserData(vm, 2, &file));

        Ogre::SceneNode* node = 0;
        SQInteger top = sq_gettop(vm);
        if(top == 3){
            SCRIPT_CHECK_RESULT(SceneNodeUserData::readSceneNodeFromUserData(vm, 3, &node));
        }else{
            node = _scene->getRootSceneNode();
        }

        AVSceneDataInserter inserter(_scene);
        WRAP_OGRE_ERROR(
            inserter.insertSceneData(file.get(), node);
        )

        return 0;
    }

    SQInteger SceneNamespace::insertParsedSceneFileGetAnimInfo(HSQUIRRELVM vm){
        ParsedSceneFilePtr file;
        SCRIPT_CHECK_RESULT(ParsedAvSceneUserData::readSceneObjectFromUserData(vm, 2, &file));

        Ogre::SceneNode* node = 0;
        SQInteger top = sq_gettop(vm);
        if(top == 3){
            SCRIPT_CHECK_RESULT(SceneNodeUserData::readSceneNodeFromUserData(vm, 3, &node));
        }else{
            node = _scene->getRootSceneNode();
        }

        AVSceneDataInserter inserter(_scene);
        AnimationInfoBlockPtr animData;
        WRAP_OGRE_ERROR(
            animData = inserter.insertSceneDataGetAnimInfo(file.get(), node);
        )
        AnimationInfoUserData::blockPtrToUserData(vm, animData);

        return 1;
    }

    SQInteger SceneNamespace::setAmbientLight(HSQUIRRELVM vm){
        Ogre::ColourValue upperVal;
        Ogre::ColourValue lowerVal;
        if(sq_gettype(vm, 2) == OT_INTEGER && sq_gettype(vm, 3) == OT_INTEGER){
            SQInteger upper, lower;
            sq_getinteger(vm, 2, &upper);
            sq_getinteger(vm, 3, &lower);

            upperVal.setAsRGBA(static_cast<Ogre::RGBA>(upper));
            lowerVal.setAsRGBA(static_cast<Ogre::RGBA>(lower));
        }else{
            //Assuming the type checks were succesful this should be the only other option.
            assert(sq_gettype(vm, 2) == OT_USERDATA && sq_gettype(vm, 3) == OT_USERDATA);
            SCRIPT_CHECK_RESULT(ColourValueUserData::readColourValueFromUserData(vm, 2, &upperVal));
            SCRIPT_CHECK_RESULT(ColourValueUserData::readColourValueFromUserData(vm, 3, &lowerVal));
        }

        Ogre::Vector3 hemisphereDir;
        SCRIPT_CHECK_RESULT(Vector3UserData::readVector3FromUserData(vm, 4, &hemisphereDir));

        _scene->setAmbientLight(upperVal, lowerVal, hemisphereDir);

        return 0;
    }

    SQInteger SceneNamespace::createTagPoint(HSQUIRRELVM vm){
        Ogre::TagPoint* point = _scene->createTagPoint();

        SceneNodeUserData::tagPointToUserData(vm, point);

        return 1;
    }

    SQInteger SceneNamespace::destroyMovableObject(HSQUIRRELVM vm){
        Ogre::MovableObject* outObject = 0;
        SCRIPT_CHECK_RESULT(MovableObjectUserData::readMovableObjectFromUserData(vm, 2, &outObject, MovableObjectType::Any));

        _scene->destroyMovableObject(outObject);

        return 0;
    }

    SQInteger SceneNamespace::setNodeDefragmentation(HSQUIRRELVM vm){
        SQBool enabled;
        sq_getbool(vm, 2, &enabled);

        BaseSingleton::getBase()->setNodeDefragmentation(enabled);

        return 0;
    }

    SQInteger SceneNamespace::defragmentNodes(HSQUIRRELVM vm){
        BaseSingleton::getBase()->defragmentNodes();

        return 0;
    }

    /**SQNamespace
    @name _scene
    @desc A namespace allowing access to the scene.
    */
    void SceneNamespace::setupNamespace(HSQUIRRELVM vm){
        /**SQFunction
        @name getRootSceneNode
        @desc Obtain a handle to the root scene node.
        @returns A sceneNode handle.
        */
        ScriptUtils::addFunction(vm, getRootSceneNode, "getRootSceneNode");
        /**SQFunction
        @name createItem
        @desc Create an item, containing a mesh.
        @param1 A string containing a mesh name, or a mesh.
        @param2 Either _SCENE_STATIC or _SCENE_DYNAMIC. Defaults to _SCENE_DYNAMIC if not provided.
        @param3 A datablock, or the name of one, for the item to be created with. Optional. Cheaper than creating an item and then calling setDatablock on it, as the item's Hlms hash is only worked out once.
        @returns A movableObject userData.
        */
        ScriptUtils::addFunction(vm, createItem, "createItem", -2, ".s|uis|u");

        /**SQFunction
        @name createCamera
        @desc Create a camera, which can be attached to a scene node to perform rendering.
        @param1:String:The name of the camera. This must be unique.
        @returns A camera object.
        */
        ScriptUtils::addFunction(vm, createCamera, "createCamera", 2, ".s");
        /**SQFunction
        @name createLight
        @desc Create a light object.
        @returns A default light object.
        */
        ScriptUtils::addFunction(vm, createLight, "createLight");
        /**SQFunction
        @name createTerrain
        @desc Create a terrain object
        @returns A terrain object.
        */
        ScriptUtils::addFunction(vm, createTerrain, "createTerrain", 2, ".u");

        /**SQFunction
        @name testRayForPosition
        @desc Perform a ray test on the Ogre scene, finding the position of the nearest collision.
        @param1:Ray: A ray object to test with.
        @param2:Integer:Raycast mask
        @returns A Vec3 if a collision was found. Null if nothing was found.
        */
        ScriptUtils::addFunction(vm, testRayForPosition, "testRayForPosition", -2, ".ui");
        /**SQFunction
        @name testRayForObject
        @desc Perform a ray test on the Ogre scene, returning the first object which is hit.
        @param1:Ray: A ray object to test with.
        @param2:Integer:Raycast mask
        @returns A movable object. Null if nothing was found.
        */
        ScriptUtils::addFunction(vm, testRayForObject, "testRayForObject", -2, ".ui");
        /**SQFunction
        @name testRayForObjectArray
        @desc Perform a ray test on the Ogre scene, returning an array containing all objects which collided.
        @param1:Ray: A ray object to test with.
        @param2:Integer:Raycast mask
        @returns An array of movable objects. Null if nothing was found.
        */
        ScriptUtils::addFunction(vm, testRayForObjectArray, "testRayForObjectArray", -2, ".ui");

        /**SQFunction
        @name createParticleSystem
        @desc Create a particle system movable object.
        @param1:String: The name of the particle system template name.
        @returns A particle system object.
        */
        ScriptUtils::addFunction(vm, createParticleSystem, "createParticleSystem", 2, ".s");
        /**SQFunction
        @name removeAllParticleSystemTemplates
        @desc Remove all the particle system templates. Useful when reloading resources.
        */
        ScriptUtils::addFunction(vm, removeAllParticleSystemTemplates, "removeAllParticleSystemTemplates");

        /**SQFunction
        @name createTagPoint
        @desc Create a tag point object, which is similar to a SceneNode.
        @returns A tag point object.
        */
        ScriptUtils::addFunction(vm, createTagPoint, "createTagPoint");
        /**SQFunction
        @name destroyMovableObject
        @desc Destroy a movable object.
        @param1:MovableObject: The movable object to destroy.
        */
        ScriptUtils::addFunction(vm, destroyMovableObject, "destroyMovableObject", 2, ".u");
        /**SQFunction
        @name setAmbientLight
        @desc Set the ambient light for the scene.
        @param1:ColourValue: An integer representing the rgba upper hemisphere colour value.
        @param2:ColourValue: An integer representing the rgba lower hemisphere colour value.
        @param3:Vector3: A direction vector representing the hemisphere direction.
        */
        ScriptUtils::addFunction(vm, setAmbientLight, "setAmbientLight", 4, ".i|ui|uu");

        /**SQFunction
        @name insertSceneFile
        @desc Load a scene file into the scene. The file will be parsed each time this is called.
        @param1:resPath:Path to the file to load.
        @param2:SceneNode:Optional scene node to insert the scene file into. If no node is provided the root node is used instead.
        */
        ScriptUtils::addFunction(vm, insertSceneFile, "insertSceneFile", -2, ".su");
        /**SQFunction
        @name parseSceneFile
        @desc Parse a scene file as a re-useable object.
        @param1:resPath:Path to the file to load.
        @returns A parsed scene file object.
        */
        ScriptUtils::addFunction(vm, parseSceneFile, "parseSceneFile", 2, ".s");
        /**SQFunction
        @name insertParsedSceneFile
        @desc Insert a previously parsed scene file.
        @param1:ParsedScene:The scene object to insert.
        @param2:SceneNode:Optional scene node to insert the scene file into. If no node is provided the root node is used instead.
        */
        ScriptUtils::addFunction(vm, insertParsedSceneFile, "insertParsedSceneFile", -2, ".uu");
        /**SQFunction
        @name insertParsedSceneFileGetAnimInfo
        @desc Insert a parsed scene file into the scene, returning an anim info object.
        @param1:ParsedScene:The scene object to insert.
        @param2:SceneNode:Optional scene node to insert the scene file into. If no node is provided the root node is used instead.
        @returns An anim object file.
        */
        ScriptUtils::addFunction(vm, insertParsedSceneFileGetAnimInfo, "insertParsedSceneFileGetAnimInfo", -2, ".uu");
        /**SQFunction
        @name notifyStaticDirty
        @desc Notify the scene manager that a static node has changed its transforms, and need to be updated.
        @param1:SceneNode:The node to update.
        */
        ScriptUtils::addFunction(vm, notifyStaticDirty, "notifyStaticDirty", 2, ".u");
        /**SQFunction
        @name setNodeDefragmentation
        @desc Set whether scene nodes are compacted automatically. By default, whenever more than 100 nodes at one hierarchy depth have been destroyed, Ogre closes the gaps by moving every node after them, which makes destroying a large hierarchy slow. With this off the gaps stay until new nodes reuse them. Switching it back on compacts all nodes once, but nodes at depths which already existed are then only compacted by defragmentNodes.
        @param1:bool: Whether nodes are compacted automatically.
        */
        ScriptUtils::addFunction(vm, setNodeDefragmentation, "setNodeDefragmentation", 2, ".b");
        /**SQFunction
        @name defragmentNodes
        @desc Compact the scene's nodes now, closing any gaps left by destroyed nodes.
        */
        ScriptUtils::addFunction(vm, defragmentNodes, "defragmentNodes");
    }

}
