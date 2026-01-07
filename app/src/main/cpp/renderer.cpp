#include "engine_types.h"
#include <cmath>
#include <android/log.h>

#define LOG_TAG "PuzzleRenderer"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// Vertex shader source
static const char* VERTEX_SHADER_SOURCE = R"(
    #version 300 es
    precision mediump float;

    layout(location = 0) in vec2 aPosition;
    layout(location = 1) in vec4 aColor;

    uniform mat4 uProjection;
    uniform mat4 uModel;

    out vec4 vColor;

    void main() {
        gl_Position = uProjection * uModel * vec4(aPosition, 0.0, 1.0);
        vColor = aColor;
    }
)";

// Fragment shader source
static const char* FRAGMENT_SHADER_SOURCE = R"(
    #version 300 es
    precision mediump float;

    in vec4 vColor;
    out vec4 fragColor;

    void main() {
        fragColor = vColor;
    }
)";

// Global game state
static GameState* gGameState = nullptr;

// Vertex structure for rendering
struct Vertex {
    float x, y;
    float r, g, b, a;
};

// Compile shader
static GLuint CompileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (shader == 0) {
        LOGE("Failed to create shader");
        return 0;
    }

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint infoLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infoLen);
        if (infoLen > 1) {
            char* infoLog = new char[infoLen];
            glGetShaderInfoLog(shader, infoLen, nullptr, infoLog);
            LOGE("Shader compilation failed: %s", infoLog);
            delete[] infoLog;
        }
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// Link program
static GLuint CreateProgram(const char* vertexSource, const char* fragmentSource) {
    GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vertexSource);
    if (vertexShader == 0) {
        return 0;
    }

    GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);
        return 0;
    }

    GLuint program = glCreateProgram();
    if (program == 0) {
        LOGE("Failed to create program");
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return 0;
    }

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint infoLen = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infoLen);
        if (infoLen > 1) {
            char* infoLog = new char[infoLen];
            glGetProgramInfoLog(program, infoLen, nullptr, infoLog);
            LOGE("Program linking failed: %s", infoLog);
            delete[] infoLog;
        }
        glDeleteProgram(program);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return 0;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

// Generate circle vertices for rounded puzzle pieces
static void GenerateCircleVertices(Vertex* vertices, int& vertexCount, GLushort* indices, int& indexCount,
                                   float cx, float cy, float radius, const Color& color, int segments = 20) {
    const float angleStep = 2.0f * M_PI / segments;

    // Center vertex
    vertices[0] = {cx, cy, color.r, color.g, color.b, color.a};

    // Perimeter vertices
    for (int i = 0; i <= segments; ++i) {
        float angle = i * angleStep;
        float x = cx + radius * cosf(angle);
        float y = cy + radius * sinf(angle);
        vertices[i + 1] = {x, y, color.r, color.g, color.b, color.a};
    }

    // Generate indices for triangle fan
    for (int i = 0; i < segments; ++i) {
        indices[i * 3] = 0;
        indices[i * 3 + 1] = i + 1;
        indices[i * 3 + 2] = i + 2;
    }

    vertexCount = segments + 2;
    indexCount = segments * 3;
}

// Generate rectangle vertices
static void GenerateRectVertices(Vertex* vertices, int& vertexCount, GLushort* indices, int& indexCount,
                                 float x, float y, float width, float height, const Color& color) {
    // Four corners
    vertices[0] = {x, y, color.r, color.g, color.b, color.a};
    vertices[1] = {x + width, y, color.r, color.g, color.b, color.a};
    vertices[2] = {x + width, y + height, color.r, color.g, color.b, color.a};
    vertices[3] = {x, y + height, color.r, color.g, color.b, color.a};

    // Two triangles
    indices[0] = 0; indices[1] = 1; indices[2] = 2;
    indices[3] = 0; indices[4] = 2; indices[5] = 3;

    vertexCount = 4;
    indexCount = 6;
}

// Initialize OpenGL
static bool InitOpenGL() {
    if (!gGameState) {
        LOGE("Game state not initialized");
        return false;
    }

    // Create shader program
    gGameState->shaderProgram = CreateProgram(VERTEX_SHADER_SOURCE, FRAGMENT_SHADER_SOURCE);
    if (gGameState->shaderProgram == 0) {
        LOGE("Failed to create shader program");
        return false;
    }

    // Generate buffers
    glGenBuffers(1, &gGameState->vertexBuffer);
    glGenBuffers(1, &gGameState->indexBuffer);

    // Set clear color
    glClearColor(0.2f, 0.3f, 0.4f, 1.0f);

    // Enable blending
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    gGameState->glInitialized = true;
    LOGI("OpenGL initialized successfully");

    return true;
}

// Initialize engine
extern "C" bool InitEngine() {
    LOGI("Initializing engine");

    // Create game state if not exists
    if (!gGameState) {
        gGameState = new GameState();
    }

    // Initialize OpenGL
    if (!InitOpenGL()) {
        LOGE("Failed to initialize OpenGL");
        return false;
    }

    gGameState->isInitialized = true;
    LOGI("Engine initialized successfully");

    return true;
}

// Render a puzzle piece
static void RenderPuzzlePiece(const PuzzlePiece& piece) {
    if (piece.state == PIECE_HIDDEN) {
        return;
    }

    // Calculate piece position with animation
    Vec2 renderPos = piece.bounds.position;
    if (piece.state == PIECE_MOVING) {
        // Simple linear interpolation for movement
        float t = gGameState->animationTime;
        if (t > 1.0f) t = 1.0f;
        renderPos = piece.bounds.position * (1.0f - t) + piece.targetPosition * t;
    }

    // Calculate piece size
    float pieceSize = std::min(piece.bounds.size.x, piece.bounds.size.y) * 0.8f;
    float radius = pieceSize / 2.0f;

    // Adjust color based on state
    Color renderColor = piece.color;
    if (piece.state == PIECE_SELECTED) {
        // Highlight selected piece
        renderColor.r = std::min(renderColor.r + 0.3f, 1.0f);
        renderColor.g = std::min(renderColor.g + 0.3f, 1.0f);
        renderColor.b = std::min(renderColor.b + 0.3f, 1.0f);
    } else if (piece.isCorrectlyPlaced) {
        // Dim locked pieces slightly
        renderColor.r *= 0.7f;
        renderColor.g *= 0.7f;
        renderColor.b *= 0.7f;
    }

    // Generate vertices for circle piece
    const int MAX_SEGMENTS = 20;
    Vertex vertices[MAX_SEGMENTS + 2];
    GLushort indices[MAX_SEGMENTS * 3];
    int vertexCount, indexCount;

    GenerateCircleVertices(vertices, vertexCount, indices, indexCount,
                          renderPos.x + piece.bounds.size.x / 2,
                          renderPos.y + piece.bounds.size.y / 2,
                          radius, renderColor);

    // Upload vertex data
    glBindBuffer(GL_ARRAY_BUFFER, gGameState->vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(Vertex), vertices, GL_STREAM_DRAW);

    // Upload index data
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gGameState->indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCount * sizeof(GLushort), indices, GL_STREAM_DRAW);

    // Set up vertex attributes
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);

    // Draw the piece
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_SHORT, nullptr);
}

// Render grid cells
static void RenderGrid() {
    if (gGameState->grid.cells.empty()) {
        return;
    }

    // Render each grid cell
    for (const auto& cell : gGameState->grid.cells) {
        // Generate vertices for grid cell outline
        Vertex vertices[4];
        GLushort indices[6];
        int vertexCount, indexCount;

        // Use highlight color if cell is occupied, otherwise use white with transparency
        Color cellColor = cell.occupied ? cell.highlightColor : Color(1.0f, 1.0f, 1.0f, 0.3f);

        // Draw cell as a rectangle
        GenerateRectVertices(vertices, vertexCount, indices, indexCount,
                            cell.bounds.position.x + 2.0f,
                            cell.bounds.position.y + 2.0f,
                            cell.bounds.size.x - 4.0f,
                            cell.bounds.size.y - 4.0f,
                            cellColor);

        // Upload vertex data
        glBindBuffer(GL_ARRAY_BUFFER, gGameState->vertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(Vertex), vertices, GL_STREAM_DRAW);

        // Upload index data
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gGameState->indexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCount * sizeof(GLushort), indices, GL_STREAM_DRAW);

        // Set up vertex attributes
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);

        // Draw the cell
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_SHORT, nullptr);
    }
}

// Render UI elements (score, timer, etc.)
static void RenderUI() {
    // For now, render a simple status bar at the top
    float statusBarHeight = 50.0f;

    Vertex vertices[4];
    GLushort indices[6];
    int vertexCount, indexCount;

    // Status bar background
    GenerateRectVertices(vertices, vertexCount, indices, indexCount,
                        0.0f, 0.0f, gGameState->screenWidth, statusBarHeight,
                        Color(0.1f, 0.1f, 0.1f, 0.8f));

    glBindBuffer(GL_ARRAY_BUFFER, gGameState->vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(Vertex), vertices, GL_STREAM_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gGameState->indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCount * sizeof(GLushort), indices, GL_STREAM_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);

    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_SHORT, nullptr);

    // Note: In a complete implementation, we would render text for score, time, etc.
    // This requires a font rendering system which is beyond the scope of this basic renderer.
}

// Render frame
extern "C" void RenderFrame() {
    if (!gGameState || !gGameState->glInitialized) {
        LOGE("Renderer not initialized");
        return;
    }

    // Clear the screen
    glClear(GL_COLOR_BUFFER_BIT);

    // Use our shader program
    glUseProgram(gGameState->shaderProgram);

    // Set up orthographic projection
    float left = 0.0f;
    float right = gGameState->screenWidth;
    float bottom = gGameState->screenHeight;
    float top = 0.0f;
    float near = -1.0f;
    float far = 1.0f;

    float ortho[16] = {
        2.0f / (right - left), 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f / (top - bottom), 0.0f, 0.0f,
        0.0f, 0.0f, -2.0f / (far - near), 0.0f,
        -(right + left) / (right - left), -(top + bottom) / (top - bottom), -(far + near) / (far - near), 1.0f
    };

    // Set projection matrix
    GLint projLoc = glGetUniformLocation(gGameState->shaderProgram, "uProjection");
    glUniformMatrix4fv(projLoc, 1, GL_FALSE, ortho);

    // Set identity model matrix
    float identity[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };

    GLint modelLoc = glGetUniformLocation(gGameState->shaderProgram, "uModel");
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, identity);

    // Render in order: grid, pieces, UI
    RenderGrid();

    for (const auto& piece : gGameState->pieces) {
        RenderPuzzlePiece(piece);
    }

    RenderUI();

    // Check for OpenGL errors
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        LOGE("OpenGL error during rendering: %d", error);
    }
}

// Shutdown engine
extern "C" void ShutdownEngine() {
    LOGI("Shutting down engine");

    if (gGameState) {
        // Clean up OpenGL resources
        if (gGameState->glInitialized) {
            if (gGameState->shaderProgram != 0) {
                glDeleteProgram(gGameState->shaderProgram);
                gGameState->shaderProgram = 0;
            }

            if (gGameState->vertexBuffer != 0) {
                glDeleteBuffers(1, &gGameState->vertexBuffer);
                gGameState->vertexBuffer = 0;
            }

            if (gGameState->indexBuffer != 0) {
                glDeleteBuffers(1, &gGameState->indexBuffer);
                gGameState->indexBuffer = 0;
            }

            gGameState->glInitialized = false;
        }

        delete gGameState;
        gGameState = nullptr;
    }

    LOGI("Engine shutdown complete");
}

// Get game state
extern "C" GameState* GetGameState() {
    if (!gGameState) {
        gGameState = new GameState();
    }
    return gGameState;
}

// Set screen size
extern "C" void SetScreenSize(int width, int height) {
    GameState* state = GetGameState();
    state->screenWidth = static_cast<float>(width);
    state->screenHeight = static_cast<float>(height);

    // Update viewport
    glViewport(0, 0, width, height);
}

// Set difficulty (stub - would affect piece count and grid size)
extern "C" void SetDifficulty(int difficulty) {
    GameState* state = GetGameState();
    state->currentDifficulty = static_cast<Difficulty>(difficulty);
}

// Shuffle pieces (stub)
extern "C" void ShufflePieces() {
    // Implementation would randomize piece positions
}

// Reset game (stub)
extern "C" void ResetGame() {
    GameState* state = GetGameState();
    if (state) {
        state->reset();
    }
}

// Pause game (stub)
extern "C" void PauseGame(bool pause) {
    GameState* state = GetGameState();
    if (state) {
        state->isPaused = pause;
    }
}

// Update logic (stub - would be implemented in separate module)
extern "C" void UpdateLogic(float deltaTime) {
    GameState* state = GetGameState();
    if (!state || state->isPaused) {
        return;
    }

    // Update game time
    if (!state->isGameOver) {
        state->gameTime += deltaTime;
    }

    // Update animations
    if (state->isAnimating) {
        state->animationTime += deltaTime * 2.0f; // 0.5 second animation
        if (state->animationTime >= 1.0f) {
            state->isAnimating = false;
            state->animationTime = 0.0f;
        }
    }
}

// Process input (stub - would be implemented in separate module)
extern "C" void ProcessInput(int x, int y, int action) {
    // Implementation would handle touch input
}// Process input implementation
extern "C" void ProcessInput(int x, int y, int action) {
    GameState* state = GetGameState();
    if (!state || state->isPaused || state->isGameOver) {
        return;
    }

    Vec2 touchPos(static_cast<float>(x), static_cast<float>(y));
    InputAction inputAction = static_cast<InputAction>(action);

    switch (inputAction) {
        case ACTION_DOWN: {
            // Check if touch is on a puzzle piece
            for (auto& piece : state->pieces) {
                if (piece.isMovable() && piece.bounds.contains(touchPos)) {
                    // Select this piece
                    state->selectedPieceId = piece.id;
                    piece.state = PIECE_SELECTED;

                    // Calculate drag offset
                    state->dragOffset = touchPos - piece.bounds.position;

                    // If piece was in a grid cell, mark it as unoccupied
                    for (auto& cell : state->grid.cells) {
                        if (cell.pieceId == piece.id) {
                            cell.occupied = false;
                            cell.pieceId = -1;
                            cell.highlightColor = Color::White();
                            break;
                        }
                    }

                    // Update piece placement status
                    if (piece.isCorrectlyPlaced) {
                        piece.isCorrectlyPlaced = false;
                        state->piecesPlaced--;
                    }

                    break;
                }
            }
            break;
        }

        case ACTION_MOVE: {
            if (state->selectedPieceId != -1) {
                // Find the selected piece
                for (auto& piece : state->pieces) {
                    if (piece.id == state->selectedPieceId && piece.isMovable()) {
                        // Update piece position
                        Vec2 newPos = touchPos - state->dragOffset;

                        // Keep piece within screen bounds
                        float margin = 20.0f;
                        newPos.x = std::max(margin, std::min(newPos.x, 
                            state->screenWidth - piece.bounds.size.x - margin));
                        newPos.y = std::max(margin + 50.0f, std::min(newPos.y, 
                            state->screenHeight - piece.bounds.size.y - margin));

                        piece.bounds.position = newPos;
                        piece.state = PIECE_MOVING;

                        // Check for grid cell proximity
                        GridCell* closestCell = nullptr;
                        float minDistance = state->grid.cellSize * 0.5f; // Snap distance

                        for (auto& cell : state->grid.cells) {
                            if (!cell.occupied) {
                                Vec2 cellCenter(
                                    cell.bounds.position.x + cell.bounds.size.x / 2,
                                    cell.bounds.position.y + cell.bounds.size.y / 2
                                );

                                Vec2 pieceCenter(
                                    piece.bounds.position.x + piece.bounds.size.x / 2,
                                    piece.bounds.position.y + piece.bounds.size.y / 2
                                );

                                float distance = (cellCenter - pieceCenter).length();
                                if (distance < minDistance) {
                                    minDistance = distance;
                                    closestCell = &cell;
                                }
                            }
                        }

                        // Highlight the closest cell
                        for (auto& cell : state->grid.cells) {
                            cell.highlightColor = Color::White();
                        }

                        if (closestCell) {
                            closestCell->highlightColor = Color::Green();
                        }

                        break;
                    }
                }
            }
            break;
        }

        case ACTION_UP:
        case ACTION_CANCEL: {
            if (state->selectedPieceId != -1) {
                // Find the selected piece
                for (auto& piece : state->pieces) {
                    if (piece.id == state->selectedPieceId) {
                        // Check if piece should snap to a grid cell
                        GridCell* targetCell = nullptr;
                        float minDistance = state->grid.cellSize * 0.5f;

                        for (auto& cell : state->grid.cells) {
                            if (!cell.occupied) {
                                Vec2 cellCenter(
                                    cell.bounds.position.x + cell.bounds.size.x / 2,
                                    cell.bounds.position.y + cell.bounds.size.y / 2
                                );

                                Vec2 pieceCenter(
                                    piece.bounds.position.x + piece.bounds.size.x / 2,
                                    piece.bounds.position.y + piece.bounds.size.y / 2
                                );

                                float distance = (cellCenter - pieceCenter).length();
                                if (distance < minDistance) {
                                    minDistance = distance;
                                    targetCell = &cell;
                                }
                            }
                        }

                        if (targetCell) {
                            // Snap piece to grid cell
                            piece.targetPosition = targetCell->bounds.position;
                            piece.state = PIECE_MOVING;
                            state->isAnimating = true;
                            state->animationTime = 0.0f;

                            // Update grid cell
                            targetCell->occupied = true;
                            targetCell->pieceId = piece.id;

                            // Check if piece is in correct position
                            if (targetCell->index == piece.correctGridIndex) {
                                piece.isCorrectlyPlaced = true;
                                piece.state = PIECE_LOCKED;
                                targetCell->highlightColor = Color::Blue();
                                state->piecesPlaced++;
                                state->score += 100;

                                // Check for game completion
                                if (state->isGameComplete()) {
                                    state->isGameOver = true;
                                    state->score += static_cast<int32_t>(1000 / state->gameTime);
                                }
                            } else {
                                piece.isCorrectlyPlaced = false;
                                targetCell->highlightColor = Color::Yellow();
                            }

                            state->movesCount++;
                        } else {
                            // Return piece to idle state
                            piece.state = PIECE_IDLE;
                        }

                        break;
                    }
                }

                // Clear selection
                state->selectedPieceId = -1;
            }

            // Clear all cell highlights
            for (auto& cell : state->grid.cells) {
                cell.highlightColor = Color::White();
            }
            break;
        }
    }
}

// Initialize game with specific difficulty
static void InitializeGameWithDifficulty(Difficulty difficulty) {
    GameState* state = GetGameState();
    if (!state) return;

    state->currentDifficulty = difficulty;

    // Set grid and piece parameters based on difficulty
    int gridSize, pieceCount;
    float pieceSize;

    switch (difficulty) {
        case DIFFICULTY_EASY:
            gridSize = 3;
            pieceCount = 6;
            pieceSize = 120.0f;
            break;
        case DIFFICULTY_MEDIUM:
            gridSize = 4;
            pieceCount = 12;
            pieceSize = 90.0f;
            break;
        case DIFFICULTY_HARD:
            gridSize = 5;
            pieceCount = 20;
            pieceSize = 70.0f;
            break;
        default:
            gridSize = 4;
            pieceCount = 12;
            pieceSize = 90.0f;
    }

    // Calculate grid position (centered)
    float gridWidth = gridSize * pieceSize;
    float gridHeight = gridSize * pieceSize;
    float gridX = (state->screenWidth - gridWidth) / 2;
    float gridY = (state->screenHeight - gridHeight) / 2 + 30.0f; // Offset for status bar

    // Initialize grid
    state->grid.initialize(gridSize, gridSize, pieceSize, Vec2(gridX, gridY));

    // Clear existing pieces
    state->pieces.clear();

    // Create puzzle pieces
    state->totalPieces = pieceCount;
    state->piecesPlaced = 0;

    // Define colors for pieces
    std::vector<Color> pieceColors = {
        Color::Red(),
        Color::Green(),
        Color::Blue(),
        Color::Yellow(),
        Color(1.0f, 0.5f, 0.0f), // Orange
        Color(0.5f, 0.0f, 1.0f), // Purple
        Color(0.0f, 1.0f, 1.0f), // Cyan
        Color(1.0f, 0.0f, 1.0f)  // Magenta
    };

    // Create pieces and assign them to grid cells
    std::vector<int> gridIndices;
    for (int i = 0; i < gridSize * gridSize; ++i) {
        gridIndices.push_back(i);
    }

    // Shuffle grid indices for random placement
    for (size_t i = 0; i < gridIndices.size(); ++i) {
        size_t j = i + (rand() % (gridIndices.size() - i));
        std::swap(gridIndices[i], gridIndices[j]);
    }

    // Create pieces
    for (int i = 0; i < pieceCount; ++i) {
        PuzzlePiece piece;
        piece.id = i;
        piece.state = PIECE_IDLE;
        piece.color = pieceColors[i % pieceColors.size()];
        piece.scale = 1.0f;
        piece.rotation = 0.0f;
        piece.correctGridIndex = gridIndices[i];
        piece.isCorrectlyPlaced = false;

        // Get the correct grid cell for this piece
        GridCell* correctCell = state->grid.getCellByIndex(piece.correctGridIndex);
        if (correctCell) {
            piece.bounds = Rect(
                correctCell->bounds.position.x + 10.0f,
                correctCell->bounds.position.y + 10.0f,
                pieceSize - 20.0f,
                pieceSize - 20.0f
            );
            piece.targetPosition = piece.bounds.position;
        }

        state->pieces.push_back(piece);
    }

    // Shuffle piece positions (move them away from grid)
    for (auto& piece : state->pieces) {
        // Random position outside grid
        float x, y;
        do {
            x = 50.0f + (rand() % static_cast<int>(state->screenWidth - 150.0f));
            y = 100.0f + (rand() % static_cast<int>(state->screenHeight - 200.0f));
        } while (state->grid.getCellAtPosition(Vec2(x, y)) != nullptr);

        piece.bounds.position = Vec2(x, y);
        piece.targetPosition = piece.bounds.position;
    }

    // Reset game metrics
    state->score = 0;
    state->movesCount = 0;
    state->gameTime = 0.0f;
    state->isGameOver = false;
    state->isPaused = false;

    LOGI("Game initialized with difficulty: %d, pieces: %d", difficulty, pieceCount);
}

// Initialize game (called from Java/Kotlin)
extern "C" void InitializeGame() {
    GameState* state = GetGameState();
    if (!state || !state->glInitialized) {
        LOGE("Cannot initialize game: engine not ready");
        return;
    }

    InitializeGameWithDifficulty(state->currentDifficulty);
    state->isInitialized = true;
}

// Get current score
extern "C" int32_t GetScore() {
    GameState* state = GetGameState();
    return state ? state->score : 0;
}

// Get game time
extern "C" float GetGameTime() {
    GameState* state = GetGameState();
    return state ? state->gameTime : 0.0f;
}

// Get completion percentage
extern "C" float GetCompletionPercentage() {
    GameState* state = GetGameState();
    return state ? state->getCompletionPercentage() : 0.0f;
}

// Check if game is complete
extern "C" bool IsGameComplete() {
    GameState* state = GetGameState();
    return state ? state->isGameComplete() : false;
}

// Check if game is paused
extern "C" bool IsGamePaused() {
    GameState* state = GetGameState();
    return state ? state->isPaused : false;
}

// Get current difficulty
extern "C" int GetCurrentDifficulty() {
    GameState* state = GetGameState();
    return state ? static_cast<int>(state->currentDifficulty) : 0;
}

// Cleanup function for engine shutdown
static void CleanupEngineResources() {
    if (gGameState) {
        // Additional cleanup if needed
        gGameState->pieces.clear();
        gGameState->grid.cells.clear();
    }
}

// Engine main initialization with parameters
extern "C" bool EngineMain(int width, int height, int difficulty) {
    // Set screen size first
    SetScreenSize(width, height);

    // Set difficulty
    SetDifficulty(difficulty);

    // Initialize engine
    if (!InitEngine()) {
        return false;
    }

    // Initialize game
    InitializeGame();

    return true;
}

// Handle screen rotation or size change
extern "C" void OnSurfaceChanged(int width, int height) {
    SetScreenSize(width, height);

    // Reinitialize game layout if game was already initialized
    GameState* state = GetGameState();
    if (state && state->isInitialized) {
        InitializeGameWithDifficulty(state->currentDifficulty);
    }
}

// Handle app pause/resume
extern "C" void OnPause() {
    GameState* state = GetGameState();
    if (state) {
        state->isPaused = true;
    }
}

extern "C" void OnResume() {
    GameState* state = GetGameState();
    if (state) {
        state->isPaused = false;
    }
}

// Utility function to generate a simple color based on piece ID
static Color GeneratePieceColor(int pieceId) {
    const Color colors[] = {
        Color::Red(),
        Color::Green(),
        Color::Blue(),
        Color::Yellow(),
        Color(1.0f, 0.5f, 0.0f), // Orange
        Color(0.5f, 0.0f, 1.0f), // Purple
        Color(0.0f, 1.0f, 1.0f), // Cyan
        Color(1.0f, 0.0f, 1.0f)  // Magenta
    };

    return colors[pieceId % 8];
}

// Debug function to print game state (useful for debugging)
extern "C" void DebugPrintState() {
    GameState* state = GetGameState();
    if (!state) {
        LOGI("Game state is null");
        return;
    }

    LOGI("Game State:");
    LOGI("  Score: %d", state->score);
    LOGI("  Time: %.1f", state->gameTime);
    LOGI("  Moves: %d", state->movesCount);
    LOGI("  Pieces placed: %d/%d", state->piecesPlaced, state->totalPieces);
    LOGI("  Completion: %.1f%%", state->getCompletionPercentage());
    LOGI("  Paused: %s", state->isPaused ? "Yes" : "No");
    LOGI("  Game Over: %s", state->isGameOver ? "Yes" : "No");
}