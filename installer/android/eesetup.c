// The APK's setup runner (libeesetup.so): an embedded Python (the CPython Android build, libpython3.14.so beside
// it in the APK) that runs the installer on the phone (android/setup/android_setup.py). The launcher calls it on a
// worker thread before the game has any data (android/java/.../Setup.java); it is not part of the game's library.
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include <android/log.h>

#define PY_SSIZE_T_CLEAN
#include <Python.h>

// Setup.run(String pythonHome, String[] argv) -> the script's exit status (argv[0]: the script)
JNIEXPORT jint JNICALL Java_net_openee64_game_Setup_run(JNIEnv* env, jclass cls, jstring inHome, jobjectArray inArgv)
{
    (void)cls;
    int theCount = (*env)->GetArrayLength(env, inArgv);
    if (theCount < 1)
        return 2;
    char** theArgv = calloc((size_t)theCount + 1, sizeof(char*));
    for (int i = 0; i < theCount; i++) {
        jstring theArg = (jstring)(*env)->GetObjectArrayElement(env, inArgv, i);
        const char* theText = (*env)->GetStringUTFChars(env, theArg, NULL);
        theArgv[i] = strdup(theText);
        (*env)->ReleaseStringUTFChars(env, theArg, theText);
        (*env)->DeleteLocalRef(env, theArg);
    }
    const char* theHome = (*env)->GetStringUTFChars(env, inHome, NULL);

    PyConfig theConfig;
    PyConfig_InitIsolatedConfig(&theConfig);
    // (Android's Python sends stdout and stderr to the system log itself: tags python.stdout, python.stderr)
    PyStatus theStatus = PyConfig_SetBytesString(&theConfig, &theConfig.home, theHome);
    if (!PyStatus_Exception(theStatus))
        theStatus = PyConfig_SetBytesString(&theConfig, &theConfig.run_filename, theArgv[0]);
    if (!PyStatus_Exception(theStatus))
        theStatus = PyConfig_SetBytesArgv(&theConfig, theCount, theArgv);
    if (!PyStatus_Exception(theStatus))
        theStatus = Py_InitializeFromConfig(&theConfig);
    PyConfig_Clear(&theConfig);
    (*env)->ReleaseStringUTFChars(env, inHome, theHome);
    int theResult;
    if (PyStatus_Exception(theStatus)) {
        __android_log_print(ANDROID_LOG_ERROR, "EE", "setup: Python did not start: %s",
                            theStatus.err_msg ? theStatus.err_msg : "?");
        theResult = 3;
    } else {
        theResult = Py_RunMain();   // runs the script, then ends the interpreter
    }
    for (int i = 0; i < theCount; i++)
        free(theArgv[i]);
    free(theArgv);
    return theResult;
}
