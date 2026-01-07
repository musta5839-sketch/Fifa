#ifndef ENGINE_TYPES_H
#define ENGINE_TYPES_H

#include <cstdint>
#include <vector>
#include <array>
#include <GLES3/gl3.h>

// Forward declarations
struct GameState;
struct PuzzlePiece;
struct PuzzleGrid;

// Input action types
enum InputAction {
    ACTION_DOWN = 0,
    ACTION_UP = 1,
    ACTION_MOVE = 2,
    ACTION_CANCEL = 3
};

// Puzzle piece state
enum PieceState {
    PIECE_IDLE = 0,
    PIECE_SELECTED = 1,
    PIECE_MOVING = 2,
    PIECE_LOCKED = 3,
    PIECE_HIDDEN = 4
};

// Game difficulty levels
enum Difficulty {
    DIFFICULTY_EASY = 0,
    DIFFICULTY_MEDIUM = 1,
    DIFFICULTY_HARD = 2
};

// Color structure for rendering
struct Color {
    float r, g, b, a;

    Color() : r(1.0f), g(1.0f), b(1.0f), a(1.0f) {}
    Color(float red, float green, float blue, float alpha = 1.0f) 
        : r(red), g(green), b(blue), a(alpha) {}

    static Color Red() { return Color(1.0f, 0.0f, 0.0f); }
    static Color Green() { return Color(0.0f, 1.0f, 0.0f); }
    static Color Blue() { return Color(0.0f, 0.0f, 1.0f); }
    static Color Yellow() { return Color(1.0f, 1.0f, 0.0f); }
    static Color White() { return Color(1.0f, 1.0f, 1.0f); }
    static Color Black() { return Color(0.0f, 0.0f, 0.0f); }
};

// 2D Vector for positions and sizes
struct Vec2 {
    float x, y;

    Vec2() : x(0.0f), y(0.0f) {}
    Vec2(float xVal, float yVal) : x(xVal), y(yVal) {}

    Vec2 operator+(const Vec2& other) const { return Vec2(x + other.x, y + other.y); }
    Vec2 operator-(const Vec2& other) const { return Vec2(x - other.x, y - other.y); }
    Vec2 operator*(float scalar) const { return Vec2(x * scalar, y * scalar); }
    bool operator==(const Vec2& other) const { return x == other.x && y == other.y; }

    float length() const { return sqrtf(x * x + y * y); }
    Vec2 normalized() const {
        float len = length();
        if (len > 0.0f) return Vec2(x / len, y / len);
        return Vec2(0.0f, 0.0f);
    }
};

// Rectangle structure for bounds checking
struct Rect {
    Vec2 position;
    Vec2 size;

    Rect() : position(0.0f, 0.0f), size(0.0f, 0.0f) {}
    Rect(float x, float y, float width, float height) 
        : position(x, y), size(width, height) {}
    Rect(const Vec2& pos, const Vec2& sz) : position(pos), size(sz) {}

    bool contains(const Vec2& point) const {
        return point.x >= position.x && 
               point.x <= position.x + size.x &&
               point.y >= position.y && 
               point.y <= position.y + size.y;
    }

    bool intersects(const Rect& other) const {
        return position.x < other.position.x + other.size.x &&
               position.x + size.x > other.position.x &&
               position.y < other.position.y + other.size.y &&
               position.y + size.y > other.position.y;
    }
};

// Puzzle piece definition
struct PuzzlePiece {
    int32_t id;
    PieceState state;
    Rect bounds;
    Vec2 targetPosition;
    Color color;
    float rotation;
    float scale;
    int32_t correctGridIndex;
    bool isCorrectlyPlaced;

    PuzzlePiece() 
        : id(-1), state(PIECE_IDLE), bounds(0, 0, 0, 0), 
          targetPosition(0, 0), color(Color::White()), 
          rotation(0.0f), scale(1.0f), correctGridIndex(-1),
          isCorrectlyPlaced(false) {}

    bool isSelected() const { return state == PIECE_SELECTED; }
    bool isMovable() const { return state != PIECE_LOCKED && state != PIECE_HIDDEN; }
};

// Puzzle grid cell definition
struct GridCell {
    int32_t index;
    Rect bounds;
    bool occupied;
    int32_t pieceId;
    Color highlightColor;

    GridCell() 
        : index(-1), bounds(0, 0, 0, 0), 
          occupied(false), pieceId(-1), 
          highlightColor(Color::White()) {}
};

// Puzzle grid definition
struct PuzzleGrid {
    int32_t rows;
    int32_t columns;
    float cellSize;
    Vec2 position;
    std::vector<GridCell> cells;

    PuzzleGrid() : rows(0), columns(0), cellSize(0.0f), position(0.0f, 0.0f) {}

    void initialize(int32_t r, int32_t c, float size, const Vec2& pos) {
        rows = r;
        columns = c;
        cellSize = size;
        position = pos;
        cells.clear();
        cells.resize(r * c);

        for (int32_t i = 0; i < rows; ++i) {
            for (int32_t j = 0; j < columns; ++j) {
                int32_t index = i * columns + j;
                cells[index].index = index;
                cells[index].bounds = Rect(
                    position.x + j * cellSize,
                    position.y + i * cellSize,
                    cellSize,
                    cellSize
                );
                cells[index].occupied = false;
                cells[index].pieceId = -1;
            }
        }
    }

    GridCell* getCellAtPosition(const Vec2& pos) {
        for (auto& cell : cells) {
            if (cell.bounds.contains(pos)) {
                return &cell;
            }
        }
        return nullptr;
    }

    GridCell* getCellByIndex(int32_t index) {
        if (index >= 0 && index < static_cast<int32_t>(cells.size())) {
            return &cells[index];
        }
        return nullptr;
    }
};

// Game state structure
struct GameState {
    // Game status
    bool isInitialized;
    bool isPaused;
    bool isGameOver;
    Difficulty currentDifficulty;

    // Game metrics
    int32_t score;
    int32_t movesCount;
    float gameTime;
    int32_t piecesPlaced;
    int32_t totalPieces;

    // Game objects
    std::vector<PuzzlePiece> pieces;
    PuzzleGrid grid;

    // Selected piece
    int32_t selectedPieceId;
    Vec2 dragOffset;

    // Game area dimensions
    float screenWidth;
    float screenHeight;

    // Rendering data
    GLuint shaderProgram;
    GLuint vertexBuffer;
    GLuint indexBuffer;
    bool glInitialized;

    // Animation state
    float animationTime;
    bool isAnimating;

    GameState() 
        : isInitialized(false), isPaused(false), isGameOver(false),
          currentDifficulty(DIFFICULTY_MEDIUM), score(0), movesCount(0),
          gameTime(0.0f), piecesPlaced(0), totalPieces(0),
          selectedPieceId(-1), dragOffset(0, 0),
          screenWidth(0.0f), screenHeight(0.0f),
          shaderProgram(0), vertexBuffer(0), indexBuffer(0),
          glInitialized(false), animationTime(0.0f), isAnimating(false) {}

    void reset() {
        isPaused = false;
        isGameOver = false;
        score = 0;
        movesCount = 0;
        gameTime = 0.0f;
        piecesPlaced = 0;
        selectedPieceId = -1;
        animationTime = 0.0f;
        isAnimating = false;

        for (auto& piece : pieces) {
            piece.state = PIECE_IDLE;
            piece.isCorrectlyPlaced = false;
        }

        for (auto& cell : grid.cells) {
            cell.occupied = false;
            cell.pieceId = -1;
        }
    }

    bool isGameComplete() const {
        return piecesPlaced >= totalPieces;
    }

    float getCompletionPercentage() const {
        if (totalPieces == 0) return 0.0f;
        return static_cast<float>(piecesPlaced) / static_cast<float>(totalPieces) * 100.0f;
    }
};

// Engine function declarations
extern "C" {
    // Core engine functions
    bool InitEngine();
    void UpdateLogic(float deltaTime);
    void RenderFrame();
    void ShutdownEngine();
    void ProcessInput(int x, int y, int action);

    // Game state management
    GameState* GetGameState();
    void SetScreenSize(int width, int height);
    void SetDifficulty(int difficulty);

    // Utility functions
    void ShufflePieces();
    void ResetGame();
    void PauseGame(bool pause);
}

#endif // ENGINE_TYPES_H