#include "engine_types.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>

// Global game state instance
static GameState g_gameState;

// Random number generator
static std::mt19937 g_rng(std::chrono::steady_clock::now().time_since_epoch().count());

// Animation constants
constexpr float PIECE_SNAP_DURATION = 0.3f;
constexpr float PIECE_SELECT_SCALE = 1.2f;
constexpr float PIECE_MIN_SCALE = 0.8f;
constexpr float PIECE_MAX_SCALE = 1.5f;
constexpr float GRID_HIGHLIGHT_DURATION = 0.5f;

// Game constants
constexpr int SCORE_PER_PIECE = 100;
constexpr int SCORE_BONUS_PERFECT = 500;
constexpr float TIME_PENALTY_PER_MOVE = 0.5f;

// Forward declarations
static void InitializeNewGame();
static void UpdatePieceAnimations(float deltaTime);
static void CheckPiecePlacement(PuzzlePiece* piece);
static void SnapPieceToGrid(PuzzlePiece* piece, GridCell* cell);
static void ReturnPieceToStart(PuzzlePiece* piece);
static void UpdateGridHighlights(float deltaTime);
static void CalculatePieceStartPositions();
static bool IsPieceInCorrectPosition(const PuzzlePiece* piece, const GridCell* cell);
static void UpdateGameCompletion();

// Core engine functions implementation
bool InitEngine() {
    if (g_gameState.isInitialized) {
        return true;
    }

    // Initialize random seed
    g_rng.seed(std::chrono::steady_clock::now().time_since_epoch().count());

    // Set default screen size if not set
    if (g_gameState.screenWidth == 0.0f || g_gameState.screenHeight == 0.0f) {
        g_gameState.screenWidth = 1080.0f;
        g_gameState.screenHeight = 1920.0f;
    }

    // Initialize game
    InitializeNewGame();

    g_gameState.isInitialized = true;
    return true;
}

void UpdateLogic(float deltaTime) {
    if (!g_gameState.isInitialized || g_gameState.isPaused) {
        return;
    }

    // Update game time if not game over
    if (!g_gameState.isGameOver) {
        g_gameState.gameTime += deltaTime;
    }

    // Update animations
    UpdatePieceAnimations(deltaTime);
    UpdateGridHighlights(deltaTime);

    // Check for game completion
    if (!g_gameState.isGameOver && g_gameState.isGameComplete()) {
        g_gameState.isGameOver = true;

        // Add bonus for perfect game (no moves beyond minimum)
        int minMoves = g_gameState.totalPieces; // Minimum one move per piece
        if (g_gameState.movesCount <= minMoves) {
            g_gameState.score += SCORE_BONUS_PERFECT;
        }
    }
}

void RenderFrame() {
    // Note: Actual OpenGL rendering would be implemented here
    // This function is declared in engine_types.h but rendering
    // implementation would be in a separate renderer module
}

void ShutdownEngine() {
    // Clean up OpenGL resources if initialized
    if (g_gameState.glInitialized) {
        if (g_gameState.vertexBuffer != 0) {
            glDeleteBuffers(1, &g_gameState.vertexBuffer);
        }
        if (g_gameState.indexBuffer != 0) {
            glDeleteBuffers(1, &g_gameState.indexBuffer);
        }
        if (g_gameState.shaderProgram != 0) {
            glDeleteProgram(g_gameState.shaderProgram);
        }
        g_gameState.glInitialized = false;
    }

    g_gameState.isInitialized = false;
}

void ProcessInput(int x, int y, int action) {
    if (!g_gameState.isInitialized || g_gameState.isPaused || g_gameState.isGameOver) {
        return;
    }

    Vec2 touchPos(static_cast<float>(x), static_cast<float>(y));

    switch (static_cast<InputAction>(action)) {
        case ACTION_DOWN: {
            // Check if touch is on a puzzle piece
            for (auto& piece : g_gameState.pieces) {
                if (piece.isMovable() && piece.bounds.contains(touchPos)) {
                    // Select this piece
                    g_gameState.selectedPieceId = piece.id;
                    piece.state = PIECE_SELECTED;
                    piece.scale = PIECE_SELECT_SCALE;

                    // Calculate drag offset from piece center
                    Vec2 pieceCenter(
                        piece.bounds.position.x + piece.bounds.size.x / 2.0f,
                        piece.bounds.position.y + piece.bounds.size.y / 2.0f
                    );
                    g_gameState.dragOffset = pieceCenter - touchPos;

                    // Bring piece to front by moving it to end of vector
                    auto it = std::find_if(g_gameState.pieces.begin(), g_gameState.pieces.end(),
                        [&](const PuzzlePiece& p) { return p.id == piece.id; });
                    if (it != g_gameState.pieces.end()) {
                        std::rotate(it, it + 1, g_gameState.pieces.end());
                    }
                    break;
                }
            }
            break;
        }

        case ACTION_MOVE: {
            if (g_gameState.selectedPieceId != -1) {
                auto it = std::find_if(g_gameState.pieces.begin(), g_gameState.pieces.end(),
                    [&](const PuzzlePiece& p) { return p.id == g_gameState.selectedPieceId; });

                if (it != g_gameState.pieces.end() && it->isMovable()) {
                    it->state = PIECE_MOVING;

                    // Update piece position with drag offset
                    Vec2 newCenter = touchPos + g_gameState.dragOffset;
                    it->bounds.position.x = newCenter.x - it->bounds.size.x / 2.0f;
                    it->bounds.position.y = newCenter.y - it->bounds.size.y / 2.0f;

                    // Check for grid cell highlighting
                    GridCell* targetCell = g_gameState.grid.getCellAtPosition(newCenter);
                    if (targetCell && !targetCell->occupied) {
                        // Highlight potential drop cell
                        targetCell->highlightColor = Color::Green();
                        targetCell->highlightColor.a = 0.5f;
                    }
                }
            }
            break;
        }

        case ACTION_UP:
        case ACTION_CANCEL: {
            if (g_gameState.selectedPieceId != -1) {
                auto it = std::find_if(g_gameState.pieces.begin(), g_gameState.pieces.end(),
                    [&](const PuzzlePiece& p) { return p.id == g_gameState.selectedPieceId; });

                if (it != g_gameState.pieces.end()) {
                    Vec2 pieceCenter(
                        it->bounds.position.x + it->bounds.size.x / 2.0f,
                        it->bounds.position.y + it->bounds.size.y / 2.0f
                    );

                    // Check if piece is over a grid cell
                    GridCell* targetCell = g_gameState.grid.getCellAtPosition(pieceCenter);

                    if (targetCell && !targetCell->occupied) {
                        // Try to place piece in this cell
                        SnapPieceToGrid(&(*it), targetCell);
                        g_gameState.movesCount++;

                        // Check if placement is correct
                        CheckPiecePlacement(&(*it));
                    } else {
                        // Return piece to its starting position
                        ReturnPieceToGrid(&(*it));
                    }

                    // Reset selection
                    it->state = PIECE_IDLE;
                    it->scale = 1.0f;
                    g_gameState.selectedPieceId = -1;
                }
            }
            break;
        }
    }
}

// Game state management implementation
GameState* GetGameState() {
    return &g_gameState;
}

void SetScreenSize(int width, int height) {
    g_gameState.screenWidth = static_cast<float>(width);
    g_gameState.screenHeight = static_cast<float>(height);

    if (g_gameState.isInitialized) {
        // Recalculate layout
        CalculatePieceStartPositions();
    }
}

void SetDifficulty(int difficulty) {
    g_gameState.currentDifficulty = static_cast<Difficulty>(difficulty);

    if (g_gameState.isInitialized) {
        InitializeNewGame();
    }
}

// Utility functions implementation
void ShufflePieces() {
    if (g_gameState.pieces.empty()) {
        return;
    }

    // Shuffle piece positions
    std::shuffle(g_gameState.pieces.begin(), g_gameState.pieces.end(), g_rng);

    // Update piece positions to shuffled locations
    CalculatePieceStartPositions();

    // Reset piece states
    for (auto& piece : g_gameState.pieces) {
        piece.state = PIECE_IDLE;
        piece.isCorrectlyPlaced = false;
        piece.scale = 1.0f;
        piece.rotation = 0.0f;
    }

    // Reset grid
    for (auto& cell : g_gameState.grid.cells) {
        cell.occupied = false;
        cell.pieceId = -1;
    }

    g_gameState.piecesPlaced = 0;
    g_gameState.selectedPieceId = -1;
}

void ResetGame() {
    g_gameState.reset();
    ShufflePieces();
}

void PauseGame(bool pause) {
    g_gameState.isPaused = pause;
}

// Internal helper functions
static void InitializeNewGame() {
    // Determine grid size based on difficulty
    int gridSize = 0;
    switch (g_gameState.currentDifficulty) {
        case DIFFICULTY_EASY:
            gridSize = 3;
            break;
        case DIFFICULTY_MEDIUM:
            gridSize = 4;
            break;
        case DIFFICULTY_HARD:
            gridSize = 5;
            break;
    }

    // Initialize grid
    float gridMargin = g_gameState.screenWidth * 0.1f;
    float availableWidth = g_gameState.screenWidth - 2.0f * gridMargin;
    float cellSize = availableWidth / gridSize;
    float gridHeight = cellSize * gridSize;
    float gridY = (g_gameState.screenHeight - gridHeight) / 2.0f;

    g_gameState.grid.initialize(gridSize, gridSize, cellSize, Vec2(gridMargin, gridY));

    // Create puzzle pieces
    g_gameState.pieces.clear();
    g_gameState.totalPieces = gridSize * gridSize;

    // Define colors for pieces
    std::vector<Color> pieceColors = {
        Color::Red(),
        Color::Green(),
        Color::Blue(),
        Color::Yellow(),
        Color(1.0f, 0.5f, 0.0f), // Orange
        Color(0.5f, 0.0f, 1.0f), // Purple
        Color(0.0f, 1.0f, 1.0f), // Cyan
        Color(1.0f, 0.0f, 1.0f), // Magenta
        Color(0.5f, 0.5f, 0.5f), // Gray
    };

    for (int i = 0; i < g_gameState.totalPieces; ++i) {
        PuzzlePiece piece;
        piece.id = i;
        piece.state = PIECE_IDLE;
        piece.correctGridIndex = i;
        piece.isCorrectlyPlaced = false;

        // Assign color based on position
        int colorIndex = i % pieceColors.size();
        piece.color = pieceColors[colorIndex];

        // Randomize scale and rotation slightly
        std::uniform_real_distribution<float> scaleDist(PIECE_MIN_SCALE, PIECE_MAX_SCALE);
        std::uniform_real_distribution<float> rotationDist(-15.0f, 15.0f);
        piece.scale = scaleDist(g_rng);
        piece.rotation = rotationDist(g_rng);

        g_gameState.pieces.push_back(piece);
    }

    // Calculate piece bounds (smaller than grid cells)
    float pieceSize = cellSize * 0.8f;
    for (auto& piece : g_gameState.pieces) {
        piece.bounds.size = Vec2(pieceSize, pieceSize);
    }

    // Shuffle pieces
    ShufflePieces();

    // Reset game state
    g_gameState.reset();
    g_gameState.totalPieces = gridSize * gridSize;
}

static void UpdatePieceAnimations(float deltaTime) {
    for (auto& piece : g_gameState.pieces) {
        if (piece.state == PIECE_MOVING || piece.state == PIECE_SELECTED) {
            continue; // User-controlled pieces don't animate
        }

        // Animate piece returning to position or snapping to grid
        if (piece.state == PIECE_LOCKED) {
            // Already locked in place, no animation needed
            continue;
        }

        // Simple idle animation: gentle floating
        if (piece.state == PIECE_IDLE && !piece.isCorrectlyPlaced) {
            float floatSpeed = 0.5f;
            float floatAmount = 2.0f;
            float time = g_gameState.gameTime * floatSpeed + piece.id;

            Vec2 offset(
                std::sin(time) * floatAmount,
                std::cos(time * 0.7f) * floatAmount
            );

            piece.bounds.position = piece.targetPosition + offset;
        }
    }

    // Update global animation timer
    if (g_gameState.isAnimating) {
        g_gameState.animationTime += deltaTime;
        if (g_gameState.animationTime >= PIECE_SNAP_DURATION) {
            g_gameState.isAnimating = false;
            g_gameState.animationTime = 0.0f;
        }
    }
}

static void CheckPiecePlacement(PuzzlePiece* piece) {
    if (!piece || piece->state != PIECE_LOCKED) {
        return;
    }

    GridCell* cell = g_gameState.grid.getCellByIndex(piece->correctGridIndex);
    if (!cell) {
        return;
    }

    // Check if piece is in its correct cell
    if (IsPieceInCorrectPosition(piece, cell)) {
        piece->isCorrectlyPlaced = true;
        g_gameState.piecesPlaced++;

        // Add score
        g_gameState.score += SCORE_PER_PIECE;

        // Update cell highlight to show correct placement
        cell->highlightColor = Color::Green();
        cell->highlightColor.a = 0.7f;

        // Check game completion
        UpdateGameCompletion();
    } else {
        // Wrong placement - highlight in red
        cell->highlightColor = Color::Red();
        cell->highlightColor.a = 0.7f;

        // Time penalty for wrong placement
        g_gameState.gameTime += TIME_PENALTY_PER_MOVE;
    }
}

static void SnapPieceToGrid(PuzzlePiece* piece, GridCell* cell) {
    if (!piece || !cell || cell->occupied) {
        return;
    }

    // Calculate target position centered in cell
    Vec2 targetPos(
        cell->bounds.position.x + (cell->bounds.size.x - piece->bounds.size.x) / 2.0f,
        cell->bounds.position.y + (cell->bounds.size.y - piece->bounds.size.y) / 2.0f
    );

    // Set piece to target position
    piece->bounds.position = targetPos;
    piece->targetPosition = targetPos;
    piece->state = PIECE_LOCKED;
    piece->scale = 1.0f;
    piece->rotation = 0.0f;

    // Update grid cell
    cell->occupied = true;
    cell->pieceId = piece->id;

    // Start animation
    g_gameState.isAnimating = true;
    g_gameState.animationTime = 0.0f;
}

static void ReturnPieceToGrid(PuzzlePiece* piece) {
    if (!piece) {
        return;
    }

    // Return piece to its current target position (start position)
    piece->bounds.position = piece->targetPosition;
    piece->state = PIECE_IDLE;
    piece->scale = 1.0f;

    // Start return animation
    g_gameState.isAnimating = true;
    g_gameState.animationTime = 0.0f;
}

static void UpdateGridHighlights(float deltaTime) {
    for (auto& cell : g_gameState.grid.cells) {
        if (cell.highlightColor.a > 0.0f) {
            // Fade out highlight
            cell.highlightColor.a -= deltaTime / GRID_HIGHLIGHT_DURATION;
            if (cell.highlightColor.a < 0.0f) {
                cell.highlightColor.a = 0.0f;
            }
        }
    }
}

static void CalculatePieceStartPositions() {
    if (g_gameState.pieces.empty()) {
        return;
    }

    // Calculate area for starting positions (above the grid)
    float startAreaY = g_gameState.grid.position.y - g_gameState.screenHeight * 0.2f;
    float startAreaHeight = g_gameState.screenHeight * 0.15f;
    float startAreaWidth = g_gameState.screenWidth * 0.8f;
    float startAreaX = (g_gameState.screenWidth - startAreaWidth) / 2.0f;

    // Arrange pieces in the start area
    int piecesPerRow = static_cast<int>(std::sqrt(g_gameState.pieces.size())) + 1;
    float pieceSpacing = startAreaWidth / (piecesPerRow + 1);

    for (size_t i = 0; i < g_gameState.pieces.size(); ++i) {
        int row = i / piecesPerRow;
        int col = i % piecesPerRow;

        float x = startAreaX + (col + 1) * pieceSpacing - g_gameState.pieces[i].bounds.size.x / 2.0f;
        float y = startAreaY + row * (g_gameState.pieces[i].bounds.size.y + 10.0f);

        g_gameState.pieces[i].bounds.position = Vec2(x, y);
        g_gameState.pieces[i].targetPosition = Vec2(x, y);
    }
}

static bool IsPieceInCorrectPosition(const PuzzlePiece* piece, const GridCell* cell) {
    if (!piece || !cell) {
        return false;
    }

    return piece->correctGridIndex == cell->index;
}

static void UpdateGameCompletion() {
    if (g_gameState.isGameComplete()) {
        g_gameState.isGameOver = true;

        // Lock all pieces
        for (auto& piece : g_gameState.pieces) {
            piece.state = PIECE_LOCKED;
        }

        // Highlight all grid cells
        for (auto& cell : g_gameState.grid.cells) {
            cell.highlightColor = Color::Green();
            cell.highlightColor.a = 0.3f;
        }
    }
}// Additional helper functions for game logic

static void HandlePieceCollision(PuzzlePiece* movingPiece) {
    if (!movingPiece || movingPiece->state != PIECE_MOVING) {
        return;
    }

    Rect movingBounds = movingPiece->bounds;

    // Check collision with other pieces
    for (auto& otherPiece : g_gameState.pieces) {
        if (otherPiece.id == movingPiece->id || 
            otherPiece.state == PIECE_LOCKED || 
            otherPiece.state == PIECE_HIDDEN) {
            continue;
        }

        if (movingBounds.intersects(otherPiece.bounds)) {
            // Calculate push direction
            Vec2 movingCenter(
                movingBounds.position.x + movingBounds.size.x / 2.0f,
                movingBounds.position.y + movingBounds.size.y / 2.0f
            );

            Vec2 otherCenter(
                otherPiece.bounds.position.x + otherPiece.bounds.size.x / 2.0f,
                otherPiece.bounds.position.y + otherPiece.bounds.size.y / 2.0f
            );

            Vec2 pushDir = otherCenter - movingCenter;
            if (pushDir.length() > 0.0f) {
                pushDir = pushDir.normalized();

                // Push the other piece slightly
                float pushAmount = 5.0f;
                otherPiece.bounds.position = otherPiece.bounds.position + pushDir * pushAmount;

                // Keep other piece within screen bounds
                otherPiece.bounds.position.x = std::max(0.0f, 
                    std::min(g_gameState.screenWidth - otherPiece.bounds.size.x, 
                            otherPiece.bounds.position.x));
                otherPiece.bounds.position.y = std::max(0.0f,
                    std::min(g_gameState.screenHeight - otherPiece.bounds.size.y,
                            otherPiece.bounds.position.y));
            }
        }
    }
}

static void UpdatePieceZOrder() {
    // Simple z-ordering: selected/moving pieces should be on top
    // This is handled in ProcessInput by rotating the vector
    // Additional logic for visual stacking could be added here
}

static void ApplyDifficultyModifiers() {
    switch (g_gameState.currentDifficulty) {
        case DIFFICULTY_EASY:
            // Larger snap radius, more forgiving placement
            break;
        case DIFFICULTY_MEDIUM:
            // Standard settings
            break;
        case DIFFICULTY_HARD:
            // Smaller pieces, rotation enabled, stricter placement
            break;
    }
}

static void ValidatePieceBounds(PuzzlePiece* piece) {
    if (!piece) return;

    // Keep piece within screen bounds
    piece->bounds.position.x = std::max(0.0f, 
        std::min(g_gameState.screenWidth - piece->bounds.size.x, 
                piece->bounds.position.x));
    piece->bounds.position.y = std::max(0.0f,
        std::min(g_gameState.screenHeight - piece->bounds.size.y,
                piece->bounds.position.y));
}

// Function to get piece by ID
static PuzzlePiece* GetPieceById(int32_t id) {
    auto it = std::find_if(g_gameState.pieces.begin(), g_gameState.pieces.end(),
        [id](const PuzzlePiece& p) { return p.id == id; });

    if (it != g_gameState.pieces.end()) {
        return &(*it);
    }
    return nullptr;
}

// Function to handle piece rotation (for future enhancement)
static void RotatePiece(PuzzlePiece* piece, float angle) {
    if (!piece || piece->state == PIECE_LOCKED) {
        return;
    }

    piece->rotation += angle;

    // Normalize rotation to 0-360 degrees
    while (piece->rotation >= 360.0f) piece->rotation -= 360.0f;
    while (piece->rotation < 0.0f) piece->rotation += 360.0f;
}

// Function to handle piece scaling (for future enhancement)
static void ScalePiece(PuzzlePiece* piece, float scaleFactor) {
    if (!piece || piece->state == PIECE_LOCKED) {
        return;
    }

    piece->scale *= scaleFactor;
    piece->scale = std::max(PIECE_MIN_SCALE, std::min(PIECE_MAX_SCALE, piece->scale));

    // Update bounds size based on scale
    float baseSize = g_gameState.grid.cellSize * 0.8f;
    piece->bounds.size = Vec2(baseSize * piece->scale, baseSize * piece->scale);
}

// Function to check if piece can be placed in cell considering rotation
static bool CanPlacePieceWithRotation(const PuzzlePiece* piece, const GridCell* cell) {
    if (!piece || !cell) return false;

    // For now, only check grid index match
    // In enhanced version, would also check rotation alignment
    return piece->correctGridIndex == cell->index;
}

// Function to calculate score based on move efficiency
static int CalculateMoveEfficiencyScore() {
    if (g_gameState.movesCount == 0) return 0;

    int minRequiredMoves = g_gameState.totalPieces;
    int extraMoves = g_gameState.movesCount - minRequiredMoves;

    if (extraMoves <= 0) {
        return SCORE_BONUS_PERFECT;
    } else if (extraMoves <= 3) {
        return 250;
    } else if (extraMoves <= 6) {
        return 100;
    }
    return 0;
}

// Function to update game statistics
static void UpdateGameStats(float deltaTime) {
    // Update average time per move
    if (g_gameState.movesCount > 0) {
        // Could calculate and store average move time here
    }

    // Update completion rate
    float completionRate = g_gameState.getCompletionPercentage();

    // Additional statistics could be tracked here
}

// Function to handle special game events
static void HandleGameEvents() {
    // Check for achievement triggers
    if (g_gameState.piecesPlaced == g_gameState.totalPieces / 2) {
        // Halfway achievement
    }

    if (g_gameState.movesCount == 1 && g_gameState.piecesPlaced > 0) {
        // First move success
    }
}

// Enhanced ProcessInput for future features
static void ProcessEnhancedInput(int x, int y, int action, int pointerId) {
    // This could handle multi-touch, gestures, etc.
    // Currently using the basic implementation from ProcessInput
}

// Function to save game state (stub for future implementation)
static void SaveGameState() {
    // Would serialize game state to persistent storage
}

// Function to load game state (stub for future implementation)
static bool LoadGameState() {
    // Would deserialize game state from persistent storage
    return false;
}

// Function to generate hint
static void GenerateHint() {
    if (g_gameState.isGameOver || g_gameState.isGameComplete()) {
        return;
    }

    // Find first unplaced piece
    for (auto& piece : g_gameState.pieces) {
        if (!piece.isCorrectlyPlaced && piece.state != PIECE_LOCKED) {
            // Highlight the piece and its target cell
            piece.scale = PIECE_SELECT_SCALE * 1.1f;
            piece.color.a = 0.8f;

            GridCell* targetCell = g_gameState.grid.getCellByIndex(piece.correctGridIndex);
            if (targetCell) {
                targetCell->highlightColor = Color::Yellow();
                targetCell->highlightColor.a = 0.6f;
            }

            // Deduct points for using hint
            g_gameState.score = std::max(0, g_gameState.score - 50);
            break;
        }
    }
}

// Function to undo last move (stub for future implementation)
static void UndoLastMove() {
    // Would track move history and revert last move
}

// Function to redo move (stub for future implementation)
static void RedoLastMove() {
    // Would track move history and reapply undone move
}

// Main game loop additional processing
static void ProcessGameLogic(float deltaTime) {
    // Update all active pieces
    for (auto& piece : g_gameState.pieces) {
        ValidatePieceBounds(&piece);

        if (piece.state == PIECE_MOVING) {
            HandlePieceCollision(&piece);
        }
    }

    UpdatePieceZOrder();
    UpdateGameStats(deltaTime);
    HandleGameEvents();

    // Auto-save every 30 seconds
    static float autoSaveTimer = 0.0f;
    autoSaveTimer += deltaTime;
    if (autoSaveTimer >= 30.0f) {
        SaveGameState();
        autoSaveTimer = 0.0f;
    }
}

// Additional public API functions for extended features
extern "C" {
    void GenerateGameHint() {
        GenerateHint();
    }

    void UndoMove() {
        UndoLastMove();
    }

    void RedoMove() {
        RedoLastMove();
    }

    void SaveCurrentGame() {
        SaveGameState();
    }

    bool LoadSavedGame() {
        return LoadGameState();
    }

    int GetCurrentScore() {
        return g_gameState.score;
    }

    float GetGameTime() {
        return g_gameState.gameTime;
    }

    int GetMovesCount() {
        return g_gameState.movesCount;
    }

    float GetCompletionPercentage() {
        return g_gameState.getCompletionPercentage();
    }

    bool IsGameComplete() {
        return g_gameState.isGameComplete();
    }

    bool IsGameOver() {
        return g_gameState.isGameOver;
    }

    bool IsGamePaused() {
        return g_gameState.isPaused;
    }
}

// Final initialization check
static bool VerifyGameState() {
    if (g_gameState.pieces.size() != static_cast<size_t>(g_gameState.totalPieces)) {
        return false;
    }

    if (g_gameState.grid.cells.size() != static_cast<size_t>(g_gameState.totalPieces)) {
        return false;
    }

    // Verify all pieces have unique IDs
    std::vector<int32_t> pieceIds;
    for (const auto& piece : g_gameState.pieces) {
        pieceIds.push_back(piece.id);
    }
    std::sort(pieceIds.begin(), pieceIds.end());
    auto last = std::unique(pieceIds.begin(), pieceIds.end());
    if (last != pieceIds.end()) {
        return false;
    }

    return true;
}

// Module initialization verification
__attribute__((constructor))
static void ModuleInit() {
    // This runs when the module is loaded
    // Could perform additional setup here
}

__attribute__((destructor))
static void ModuleCleanup() {
    // This runs when the module is unloaded
    ShutdownEngine();
}