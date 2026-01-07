#include "engine_types.h"
#include <jni.h>
#include <android/log.h>
#include <cmath>

#define LOG_TAG "PuzzleGame"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// Global game state pointer
static GameState* g_gameState = nullptr;

// Engine initialization flag
static bool g_engineInitialized = false;

// Last frame time for delta calculation
static long long g_lastFrameTime = 0;

// JNI function implementations
extern "C" {

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeInit(JNIEnv* env, jobject thiz, jint width, jint height) {
    LOGI("nativeInit called with screen size: %dx%d", width, height);

    if (!g_engineInitialized) {
        if (InitEngine()) {
            g_engineInitialized = true;
            g_gameState = GetGameState();
            SetScreenSize(width, height);
            LOGI("Engine initialized successfully");
        } else {
            LOGE("Failed to initialize engine");
        }
    } else {
        SetScreenSize(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeLoop(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        LOGE("Engine not initialized, skipping loop");
        return;
    }

    // Calculate delta time
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    long long currentTime = now.tv_sec * 1000000000LL + now.tv_nsec;

    float deltaTime = 0.0f;
    if (g_lastFrameTime > 0) {
        deltaTime = static_cast<float>(currentTime - g_lastFrameTime) / 1000000000.0f;
    }
    g_lastFrameTime = currentTime;

    // Cap delta time to avoid large jumps
    if (deltaTime > 0.1f) {
        deltaTime = 0.1f;
    }

    // Update game logic
    if (!g_gameState->isPaused) {
        UpdateLogic(deltaTime);
    }

    // Render frame
    RenderFrame();
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeTouch(JNIEnv* env, jobject thiz, 
                                                   jfloat x, jfloat y, jint action) {
    if (!g_engineInitialized || !g_gameState) {
        return;
    }

    // Convert touch coordinates to game coordinates
    // Android touch coordinates have origin at top-left, OpenGL at bottom-left
    float gameX = x;
    float gameY = g_gameState->screenHeight - y;

    ProcessInput(static_cast<int>(gameX), static_cast<int>(gameY), action);
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativePause(JNIEnv* env, jobject thiz, jboolean pause) {
    if (!g_engineInitialized || !g_gameState) {
        return;
    }

    PauseGame(pause);
    LOGI("Game %s", pause ? "paused" : "resumed");
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeShutdown(JNIEnv* env, jobject thiz) {
    LOGI("nativeShutdown called");

    if (g_engineInitialized) {
        ShutdownEngine();
        g_engineInitialized = false;
        g_gameState = nullptr;
        g_lastFrameTime = 0;
        LOGI("Engine shutdown complete");
    }
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeSetDifficulty(JNIEnv* env, jobject thiz, jint difficulty) {
    if (!g_engineInitialized || !g_gameState) {
        return;
    }

    SetDifficulty(difficulty);
    LOGI("Difficulty set to: %d", difficulty);
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeResetGame(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return;
    }

    ResetGame();
    LOGI("Game reset");
}

JNIEXPORT void JNICALL
Java_com_native_generated_MainActivity_nativeShuffle(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return;
    }

    ShufflePieces();
    LOGI("Pieces shuffled");
}

JNIEXPORT jint JNICALL
Java_com_native_generated_MainActivity_nativeGetScore(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0;
    }

    return g_gameState->score;
}

JNIEXPORT jint JNICALL
Java_com_native_generated_MainActivity_nativeGetMoves(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0;
    }

    return g_gameState->movesCount;
}

JNIEXPORT jfloat JNICALL
Java_com_native_generated_MainActivity_nativeGetGameTime(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0.0f;
    }

    return g_gameState->gameTime;
}

JNIEXPORT jint JNICALL
Java_com_native_generated_MainActivity_nativeGetPiecesPlaced(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0;
    }

    return g_gameState->piecesPlaced;
}

JNIEXPORT jint JNICALL
Java_com_native_generated_MainActivity_nativeGetTotalPieces(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0;
    }

    return g_gameState->totalPieces;
}

JNIEXPORT jfloat JNICALL
Java_com_native_generated_MainActivity_nativeGetCompletion(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return 0.0f;
    }

    return g_gameState->getCompletionPercentage();
}

JNIEXPORT jboolean JNICALL
Java_com_native_generated_MainActivity_nativeIsGameComplete(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return JNI_FALSE;
    }

    return g_gameState->isGameComplete() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_native_generated_MainActivity_nativeIsPaused(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return JNI_FALSE;
    }

    return g_gameState->isPaused ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_native_generated_MainActivity_nativeIsGameOver(JNIEnv* env, jobject thiz) {
    if (!g_engineInitialized || !g_gameState) {
        return JNI_FALSE;
    }

    return g_gameState->isGameOver ? JNI_TRUE : JNI_FALSE;
}

} // extern "C"