// Name:       ZAINAB FAHEEM
// Student ID: 260201017
// Section:    B
//
// ============================================================
//  game.cpp  –  Rush Hour Game
//  Department of Computing
//
//  HOW TO BUILD AND RUN:
//    1. bash install-libraries.sh   (only needed once)
//    2. make
//    3. ./game
//
//  Pick up passengers and drop them at the green cell.
//  You need 100 points in 3 minutes to win.
// ============================================================

#include "util.h"    // drawing helpers (DrawCircle, DrawSquare, etc.)
#include <iostream>  // for cout / cin
#include <fstream>   // for reading and writing files
#include <string>    // for string
#include <cmath>     // for cos, sin, sqrt, etc.
#include <cstdlib>   // for rand

using namespace std;


// ----- constants and structs -----

// sizes (in pixels)
const int WINDOW_WIDTH  = 900;
const int WINDOW_HEIGHT = 680;
const int BOARD_SIZE = 20;      // 20 rows and 20 columns
const int CELL    = 32;         // size of one cell
const int BOARD_X = 10;         // bottom left corner of the board
const int BOARD_Y = 20;
const int PANEL_X = 670;        // where the text on the right starts

// what can be in a cell
const int ROAD     = 0;
const int BUILDING = 1;
const int TREE     = 2;
const int BOX      = 3;

// directions
// ROW_CHANGE and COL_CHANGE are how much row/col changes when we move
// one cell that way. Row 0 is at the top so going up is -1.
const int NO_DIRECTION = -1;
const int UP    = 0;
const int DOWN  = 1;
const int LEFT  = 2;
const int RIGHT = 3;
const int ROW_CHANGE[4] = { -1, 1, 0, 0 };
const int COL_CHANGE[4] = { 0, 0, -1, 1 };

// rules of the game
const int GAME_SECONDS    = 180;
const int WINNING_SCORE   = 100;
const int MIN_PASSENGERS  = 3;
const int MAX_PASSENGERS  = 5;
const int STARTING_CARS   = 4;
const int TREE_COUNT      = 5;
const int BOX_COUNT       = 5;
const int BUILDING_CELLS  = 140;    // 35% of 400

// speeds (pixels moved every tick)
const int   TICK_MS       = 20;     // timer runs every 20 ms
const float YELLOW_SPEED  = 3.4;
const float RED_SPEED     = 2.7;
const float CAR_SPEED     = 1.2;
const float CAR_SPEED_UP  = 0.2;    // added after every 2 drops

// for the leaderboard
const int    HIGH_SCORE_COUNT = 5;
const string HIGH_SCORE_FILE  = "highscores.txt";
const int    MAX_NAME_LENGTH  = 12;

// which screen is showing
const int MENU        = 0;
const int LEADERBOARD = 1;
const int CHOOSE_TAXI = 2;
const int ENTER_NAME  = 3;
const int PLAYING     = 4;
const int GAME_OVER   = 5;

// our own colors (r, g, b), the rest are in util.h
float roadColor[3]        = { 0.27, 0.28, 0.31 };
float roadLineColor[3]    = { 0.34, 0.35, 0.38 };
float backgroundColor[3]  = { 0.08, 0.09, 0.14 };
float destinationColor[3] = { 0.10, 0.85, 0.25 };
float treeColor[3]        = { 0.13, 0.42, 0.20 };
float windowColor[3]      = { 1.00, 0.88, 0.45 };
float glassColor[3]       = { 0.75, 0.90, 1.00 };
float taxiYellow[3]       = { 1.00, 0.80, 0.05 };
float taxiRed[3]          = { 0.88, 0.12, 0.12 };

// other cars can't be red or yellow
const int CAR_COLOR_COUNT = 5;
float carColors[CAR_COLOR_COUNT][3] = {
    { 0.25, 0.50, 0.95 },   // blue
    { 0.20, 0.75, 0.70 },   // teal
    { 0.65, 0.40, 0.85 },   // purple
    { 0.90, 0.90, 0.92 },   // white
    { 0.55, 0.80, 0.35 }    // light green
};

const int BUILDING_COLOR_COUNT = 4;
float buildingColors[BUILDING_COLOR_COUNT][3] = {
    { 0.62, 0.33, 0.32 },
    { 0.33, 0.45, 0.70 },
    { 0.66, 0.50, 0.30 },
    { 0.28, 0.55, 0.54 }
};

// used for the taxi and the other cars
// row, col = the cell it is going to
// x, y = where it is right now in pixels
struct Vehicle {
    int row, col;
    float x, y;
    int direction;
    float* color;
    bool isTouchingTaxi;    // so one crash is not counted again and again
    bool taxiIsBehind;      // for checking overtakes
};

struct Passenger {
    int row, col;
};


// ============================================================
//  GLOBAL VARIABLES
//  Variables declared here are accessible from every function.
//  Think of them as the "memory" of your game.
// ============================================================

// dynamic arrays, made when a game starts and deleted when it ends
int** board = NULL;             // board[row][col]
Vehicle* cars = NULL;           // one more car after every 2 drops
Passenger* passengers = NULL;   // people waiting
int carCount = 0;
int passengerCount = 0;

// taxi
Vehicle taxi;
bool taxiIsRed = false;
float taxiSpeed = 0;
float carSpeed = 0;
int wantedDirection = NO_DIRECTION;     // arrow key that was pressed
bool arrowKeyIsDown = false;            // still holding it?
bool arrowKeyWasUsed = false;           // did the taxi move for this key press yet?

// passenger sitting in the taxi
bool hasPassenger = false;
int destinationRow = 0;
int destinationCol = 0;

int distances[BOARD_SIZE][BOARD_SIZE];  // filled by findDistances()

// current game
int screen = MENU;
string playerName = "";
int score = 0;
int dropCount = 0;
int startTime = 0;              // in milliseconds
int secondsLeft = 0;
string message = "";            // shown on the right side

// top 5 scores
int highScores[HIGH_SCORE_COUNT];
string highScoreNames[HIGH_SCORE_COUNT];


// ----- small helper functions -----

// random number from low to high (both included)
int randomBetween(int low, int high) {
    return low + rand() % (high - low + 1);
}

// change col/row into pixels
// y is flipped because in OpenGL y = 0 is at the bottom
float columnToX(int col) {
    return BOARD_X + col * CELL;
}

float rowToY(int row) {
    return BOARD_Y + (BOARD_SIZE - 1 - row) * CELL;
}

bool isInsideBoard(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

// road with no building, tree or box on it
bool isRoad(int row, int col) {
    return isInsideBoard(row, col) && board[row][col] == ROAD;
}

// gives the index of the passenger in this cell, -1 if nobody is there
int findPassengerAt(int row, int col) {
    for (int i = 0; i < passengerCount; i++) {
        if (passengers[i].row == row && passengers[i].col == col) {
            return i;
        }
    }
    return -1;
}

// road and no passenger standing on it
// (moving cars are not checked here)
bool isOpen(int row, int col) {
    return isRoad(row, col) && findPassengerAt(row, col) == -1;
}

// Breadth first search (BFS).
// Starts from one cell and spreads out, first the cells 1 move away, then
// 2 moves and so on. Saves the number of moves in distances[][].
// If a cell can't be reached it stays -1.
void findDistances(int startRow, int startCol) {
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            distances[row][col] = -1;
        }
    }

    int queueRow[BOARD_SIZE * BOARD_SIZE];
    int queueCol[BOARD_SIZE * BOARD_SIZE];
    int first = 0;      // front of the queue
    int last = 0;       // end of the queue

    distances[startRow][startCol] = 0;
    queueRow[last] = startRow;
    queueCol[last] = startCol;
    last++;

    while (first < last) {
        int row = queueRow[first];
        int col = queueCol[first];
        first++;

        for (int d = UP; d <= RIGHT; d++) {
            int newRow = row + ROW_CHANGE[d];
            int newCol = col + COL_CHANGE[d];
            if (!isOpen(newRow, newCol) || distances[newRow][newCol] != -1) {
                continue;       // blocked or already done
            }
            distances[newRow][newCol] = distances[row][col] + 1;
            queueRow[last] = newRow;
            queueCol[last] = newCol;
            last++;
        }
    }
}

// checks that the taxi can get to every open cell
bool everythingIsReachable() {
    findDistances(taxi.row, taxi.col);
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (isOpen(row, col) && distances[row][col] == -1) {
                return false;
            }
        }
    }
    return true;
}

int oppositeDirection(int direction) {
    if (direction == UP)   return DOWN;
    if (direction == DOWN) return UP;
    if (direction == LEFT) return RIGHT;
    return LEFT;
}

void changeScore(int points, string reason) {
    score += points;
    if (points > 0) {
        message = "+" + Num2Str(points) + "  " + reason;
    } else {
        message = Num2Str(points) + "  " + reason;
    }
}


// ----- high scores (file handling) -----
// each line in highscores.txt is: score name

void loadHighScores() {
    // clear the list first, empty name = empty place
    for (int i = 0; i < HIGH_SCORE_COUNT; i++) {
        highScores[i] = 0;
        highScoreNames[i] = "";
    }

    // first time there is no file, so the list just stays empty
    ifstream file(HIGH_SCORE_FILE.c_str());
    int fileScore;
    int count = 0;
    while (count < HIGH_SCORE_COUNT && file >> fileScore) {
        file.ignore();      // skip the space before the name
        highScores[count] = fileScore;
        getline(file, highScoreNames[count]);
        count++;
    }
    file.close();
}

void saveHighScores() {
    ofstream file(HIGH_SCORE_FILE.c_str());
    if (!file) {
        cout << "Could not write " << HIGH_SCORE_FILE << endl;
        return;
    }
    for (int i = 0; i < HIGH_SCORE_COUNT; i++) {
        if (highScoreNames[i] != "") {
            file << highScores[i] << " " << highScoreNames[i] << endl;
        }
    }
    file.close();
}

// puts the score in the top 5 if it is high enough
void addHighScore(string name, int newScore) {
    if (newScore <= 0) {
        return;
    }

    // find where the new score should go
    int place = 0;
    while (place < HIGH_SCORE_COUNT && highScoreNames[place] != "" && highScores[place] >= newScore) {
        place++;
    }
    if (place == HIGH_SCORE_COUNT) {
        return;     // not in the top 5
    }

    // shift the lower scores down by one
    for (int i = HIGH_SCORE_COUNT - 1; i > place; i--) {
        highScores[i] = highScores[i - 1];
        highScoreNames[i] = highScoreNames[i - 1];
    }
    highScores[place] = newScore;
    highScoreNames[place] = name;
    saveHighScores();
}


// ----- creating the board, passengers and cars -----

// building can go here only if there is road all around it
bool canPlaceBuilding(int top, int left, int height, int width) {
    for (int row = top - 1; row <= top + height; row++) {
        for (int col = left - 1; col <= left + width; col++) {
            if (!isRoad(row, col)) {
                return false;
            }
        }
    }
    return true;
}

// Puts random buildings on the empty board.
// They never touch each other or the edge, so no road gets closed off.
// Returns false if we couldn't fill exactly 35%.
bool placeBuildings() {
    int cellsLeft = BUILDING_CELLS;
    for (int tries = 0; tries < 2000 && cellsLeft > 0; tries++) {
        int height = randomBetween(2, 5);
        int width = randomBetween(2, 5);
        int top = randomBetween(1, BOARD_SIZE - 2);
        int left = randomBetween(1, BOARD_SIZE - 2);

        if (height * width <= cellsLeft && canPlaceBuilding(top, left, height, width)) {
            for (int row = top; row < top + height; row++) {
                for (int col = left; col < left + width; col++) {
                    board[row][col] = BUILDING;
                }
            }
            cellsLeft -= height * width;
        }
    }
    return cellsLeft == 0;
}

// puts trees or boxes on random road cells
// but not where they block the way
void placeObstacles(int type, int count) {
    int placed = 0;
    while (placed < count) {
        int row = randomBetween(0, BOARD_SIZE - 1);
        int col = randomBetween(0, BOARD_SIZE - 1);
        bool isTaxiCell = (row == taxi.row && col == taxi.col);
        if (isRoad(row, col) && !isTaxiCell) {
            board[row][col] = type;
            if (everythingIsReachable()) {
                placed++;
            } else {
                board[row][col] = ROAD;     // blocks the way, remove it
            }
        }
    }
}

// makes a new random board (place the taxi before calling this)
void createBoard() {
    // 2D dynamic array, one pointer for each row
    board = new int*[BOARD_SIZE];
    for (int row = 0; row < BOARD_SIZE; row++) {
        board[row] = new int[BOARD_SIZE];
    }

    // make everything road, then add buildings
    // if we don't get exactly 35% clear it and try again
    do {
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                board[row][col] = ROAD;
            }
        }
    } while (!placeBuildings());

    placeObstacles(TREE, TREE_COUNT);
    placeObstacles(BOX, BOX_COUNT);
}

// true if the cell is completely empty
bool isCellFree(int row, int col) {
    if (!isRoad(row, col) || findPassengerAt(row, col) != -1) {
        return false;
    }
    if (taxi.row == row && taxi.col == col) {
        return false;
    }
    if (hasPassenger && destinationRow == row && destinationCol == col) {
        return false;
    }
    // cars can be between two cells so we check pixels
    for (int i = 0; i < carCount; i++) {
        if (fabs(cars[i].x - columnToX(col)) < CELL && fabs(cars[i].y - rowToY(row)) < CELL) {
            return false;
        }
    }
    return true;
}

// finds a random empty cell and puts it in row and col using pointers
void findFreeCell(int* row, int* col) {
    do {
        *row = randomBetween(0, BOARD_SIZE - 1);
        *col = randomBetween(0, BOARD_SIZE - 1);
    } while (!isCellFree(*row, *col));
}

// adds one passenger
// the taxi can't drive through people so they must not block a road
void addPassenger() {
    if (passengerCount == MAX_PASSENGERS) {
        return;
    }
    bool isGoodPlace = false;
    while (!isGoodPlace) {
        int row, col;
        findFreeCell(&row, &col);
        passengers[passengerCount].row = row;
        passengers[passengerCount].col = col;
        passengerCount++;

        isGoodPlace = everythingIsReachable();
        if (!isGoodPlace) {
            passengerCount--;       // bad place, try again
        }
    }
}

// puts a vehicle exactly on a cell
void placeVehicle(Vehicle* vehicle, int row, int col) {
    vehicle->row = row;
    vehicle->col = col;
    vehicle->x = columnToX(col);
    vehicle->y = rowToY(row);
    vehicle->direction = RIGHT;
    vehicle->isTouchingTaxi = false;
    vehicle->taxiIsBehind = false;
}

// adds one car
// the array can't grow, so make a bigger one, copy the cars and delete the old one
void addCar() {
    // don't put it too close to the taxi
    int row, col;
    do {
        findFreeCell(&row, &col);
    } while (abs(row - taxi.row) + abs(col - taxi.col) < 6);

    Vehicle* biggerArray = new Vehicle[carCount + 1];
    for (int i = 0; i < carCount; i++) {
        biggerArray[i] = cars[i];
    }
    delete[] cars;
    cars = biggerArray;

    placeVehicle(&cars[carCount], row, col);
    cars[carCount].direction = randomBetween(UP, RIGHT);
    cars[carCount].color = carColors[carCount % CAR_COLOR_COUNT];
    carCount++;
}


// ----- moving the taxi and the cars -----

// moves value closer to target but never past it
void moveTowards(float* value, float target, float step) {
    if (*value < target) {
        *value = min(*value + step, target);
    } else {
        *value = max(*value - step, target);
    }
}

void moveVehicle(Vehicle* vehicle, float speed) {
    moveTowards(&vehicle->x, columnToX(vehicle->col), speed);
    moveTowards(&vehicle->y, rowToY(vehicle->row), speed);
}

bool hasReachedCell(Vehicle* vehicle) {
    return vehicle->x == columnToX(vehicle->col) && vehicle->y == rowToY(vehicle->row);
}

// moves the taxi to the next cell when an arrow key is pressed
void steerTaxi() {
    if (wantedDirection == NO_DIRECTION) {
        return;
    }
    arrowKeyWasUsed = true;
    taxi.direction = wantedDirection;
    int newRow = taxi.row + ROW_CHANGE[wantedDirection];
    int newCol = taxi.col + COL_CHANGE[wantedDirection];
    bool didCrash = false;

    if (isRoad(newRow, newCol)) {
        if (findPassengerAt(newRow, newCol) != -1) {
            changeScore(-5, "Hit a person!");
            didCrash = true;
        } else {
            taxi.row = newRow;
            taxi.col = newCol;
        }
    } else if (isInsideBoard(newRow, newCol) && board[newRow][newCol] != BUILDING) {
        // must be a tree or a box
        if (taxiIsRed) {
            changeScore(-2, "Hit an obstacle!");
        } else {
            changeScore(-4, "Hit an obstacle!");
        }
        didCrash = true;
    }

    // after a crash the key has to be pressed again,
    // otherwise points get cut on every tick
    if (didCrash || !arrowKeyIsDown) {
        wantedDirection = NO_DIRECTION;
    }
}

// is there a car in this cell or going to it
bool hasCarAt(int row, int col) {
    for (int i = 0; i < carCount; i++) {
        if (cars[i].row == row && cars[i].col == col) {
            return true;
        }
    }
    return false;
}

// is the taxi going to this cell or still leaving it
bool hasTaxiAt(int row, int col) {
    if (taxi.row == row && taxi.col == col) {
        return true;
    }
    return fabs(taxi.x - columnToX(col)) < CELL && fabs(taxi.y - rowToY(row)) < CELL;
}

// saves the directions a car can go in options[] and returns how many
int findOptions(Vehicle* car, bool avoidCars, bool avoidPeople, int* options) {
    int count = 0;
    for (int d = UP; d <= RIGHT; d++) {
        int row = car->row + ROW_CHANGE[d];
        int col = car->col + COL_CHANGE[d];
        bool isBlocked = !isRoad(row, col);
        if (avoidCars && (hasCarAt(row, col) || hasTaxiAt(row, col))) {
            isBlocked = true;
        }
        if (avoidPeople && findPassengerAt(row, col) != -1) {
            isBlocked = true;
        }
        if (!isBlocked) {
            options[count] = d;
            count++;
        }
    }
    return count;
}

// picks the next cell for a car
void steerCar(Vehicle* car) {
    int options[4];
    int count = findOptions(car, true, true, options);

    // cars are not allowed to stop, so if a car is stuck let it
    // go past other cars, and past people only if nothing else works
    if (count == 0) count = findOptions(car, false, true, options);
    if (count == 0) count = findOptions(car, false, false, options);

    bool canGoStraight = false;
    for (int i = 0; i < count; i++) {
        if (options[i] == car->direction) {
            canGoStraight = true;
        }
    }

    // mostly go straight, turn sometimes
    if (!canGoStraight || randomBetween(1, 100) > 80) {
        int back = oppositeDirection(car->direction);
        int choice;
        do {
            choice = options[randomBetween(0, count - 1)];
        } while (choice == back && count > 1);      // turn back only if there is no other way
        car->direction = choice;
    }
    car->row += ROW_CHANGE[car->direction];
    car->col += COL_CHANGE[car->direction];
}

void checkCrash(Vehicle* car) {
    // 0.7 so that it only counts when they really touch
    bool isTouching = fabs(car->x - taxi.x) < CELL * 0.7 && fabs(car->y - taxi.y) < CELL * 0.7;

    // cut points only once for each crash
    if (isTouching && !car->isTouchingTaxi) {
        if (taxiIsRed) {
            changeScore(-3, "Hit a car!");
        } else {
            changeScore(-2, "Hit a car!");
        }
    }
    car->isTouchingTaxi = isTouching;
}

// overtake = both going the same way in lanes next to each other
// and the taxi goes from behind the car to in front of it
void checkOvertake(Vehicle* car) {
    float ahead;        // how far the taxi is in front, negative means behind
    float sideways;     // gap between the two lanes
    if (car->direction == LEFT || car->direction == RIGHT) {
        ahead = taxi.x - car->x;
        sideways = fabs(taxi.y - car->y);
    } else {
        ahead = taxi.y - car->y;
        sideways = fabs(taxi.x - car->x);
    }
    if (car->direction == LEFT || car->direction == DOWN) {
        ahead = -ahead;
    }

    if (taxi.direction != car->direction || sideways > CELL * 1.5 || car->isTouchingTaxi) {
        car->taxiIsBehind = false;
    } else if (ahead < 0) {
        car->taxiIsBehind = true;
    } else if (car->taxiIsBehind && ahead > CELL / 2) {
        changeScore(1, "Overtook a car!");
        car->taxiIsBehind = false;
    }
}


// ----- picking up and dropping passengers -----

// checks the 4 cells around the taxi for a passenger, -1 if none
int findPassengerNextToTaxi() {
    for (int d = UP; d <= RIGHT; d++) {
        int index = findPassengerAt(taxi.row + ROW_CHANGE[d], taxi.col + COL_CHANGE[d]);
        if (index != -1) {
            return index;
        }
    }
    return -1;
}

void pickUpPassenger(int index) {
    int pickupRow = passengers[index].row;
    int pickupCol = passengers[index].col;

    // remove this passenger by putting the last one in their place
    passengers[index] = passengers[passengerCount - 1];
    passengerCount--;

    // destination can't be the same as the pickup place
    do {
        findFreeCell(&destinationRow, &destinationCol);
    } while (destinationRow == pickupRow && destinationCol == pickupCol);
    hasPassenger = true;
    message = "Drive to the green cell!";

    if (passengerCount < MIN_PASSENGERS) {
        addPassenger();
    }
}

void dropPassenger() {
    hasPassenger = false;
    dropCount++;
    changeScore(10, "Passenger dropped!");
    addPassenger();

    // after every 2 drops add a car and make the cars faster
    if (dropCount % 2 == 0) {
        addCar();
        carSpeed += CAR_SPEED_UP;
    }
}

void handleSpacebar() {
    if (hasPassenger) {
        if (taxi.row == destinationRow && taxi.col == destinationCol) {
            dropPassenger();
        } else {
            message = "Go to the green cell first.";
        }
    } else {
        int index = findPassengerNextToTaxi();
        if (index != -1) {
            pickUpPassenger(index);
        } else {
            message = "No passenger next to you.";
        }
    }
}


// ----- starting and finishing a game -----

void startGame() {
    score = 0;
    dropCount = 0;
    hasPassenger = false;
    wantedDirection = NO_DIRECTION;
    arrowKeyIsDown = false;
    arrowKeyWasUsed = false;
    message = "Find a passenger!";
    carSpeed = CAR_SPEED;

    placeVehicle(&taxi, 0, 0);      // top left corner
    createBoard();

    if (taxiIsRed) {
        taxi.color = taxiRed;
        taxiSpeed = RED_SPEED;
    } else {
        taxi.color = taxiYellow;
        taxiSpeed = YELLOW_SPEED;
    }

    carCount = 0;
    for (int i = 0; i < STARTING_CARS; i++) {
        addCar();
    }

    passengers = new Passenger[MAX_PASSENGERS];
    passengerCount = 0;
    int wanted = randomBetween(MIN_PASSENGERS, MAX_PASSENGERS);
    for (int i = 0; i < wanted; i++) {
        addPassenger();
    }

    startTime = glutGet(GLUT_ELAPSED_TIME);
    secondsLeft = GAME_SECONDS;
    screen = PLAYING;
}

// moves everything a little, called on every tick
void updateGame() {
    if (hasReachedCell(&taxi)) {
        steerTaxi();
    }
    moveVehicle(&taxi, taxiSpeed);

    for (int i = 0; i < carCount; i++) {
        if (hasReachedCell(&cars[i])) {
            steerCar(&cars[i]);
        }
        moveVehicle(&cars[i], carSpeed);
        checkCrash(&cars[i]);
        checkOvertake(&cars[i]);
    }
}

// delete everything we made with new
void freeGameMemory() {
    for (int row = 0; row < BOARD_SIZE; row++) {
        delete[] board[row];
    }
    delete[] board;
    delete[] cars;
    delete[] passengers;
    board = NULL;
    cars = NULL;
    passengers = NULL;
    carCount = 0;
    passengerCount = 0;
}

void finishGame() {
    addHighScore(playerName, score);
    freeGameMemory();
    screen = GAME_OVER;
}


// ----- drawing -----

void drawText(float x, float y, string text, float* color) {
    glColor3fv(color);      // color has to be set before the position
    glRasterPos2f(x, y);
    for (int i = 0; i < (int)text.length(); i++) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, text[i]);
    }
}

// text in the middle of the window
void drawCenteredText(float y, string text, float* color) {
    int width = 0;
    for (int i = 0; i < (int)text.length(); i++) {
        width += glutBitmapWidth(GLUT_BITMAP_HELVETICA_18, text[i]);
    }
    drawText((WINDOW_WIDTH - width) / 2, y, text, color);
}

// big heading in the middle
// this font is very big so we make it smaller with glScalef
void drawTitle(float y, string text, float* color) {
    const float SCALE = 0.5;
    int width = 0;
    for (int i = 0; i < (int)text.length(); i++) {
        width += glutStrokeWidth(GLUT_STROKE_ROMAN, text[i]);
    }

    glColor3fv(color);
    glLineWidth(6);
    glPushMatrix();
    glTranslatef((WINDOW_WIDTH - width * SCALE) / 2, y, 0);
    glScalef(SCALE, SCALE, 1);
    for (int i = 0; i < (int)text.length(); i++) {
        glutStrokeCharacter(GLUT_STROKE_ROMAN, text[i]);
    }
    glPopMatrix();
}

// x, y is the bottom left corner
// everything is multiplied by size so we can use it for big and small cars
void drawCar(float x, float y, float size, float* color, bool isTaxi) {
    // body and roof
    DrawRectangle(x + size * 0.06, y + size * 0.22, size * 0.90, size * 0.32, color);
    DrawRectangle(x + size * 0.24, y + size * 0.50, size * 0.54, size * 0.28, color);

    // windows
    DrawRectangle(x + size * 0.30, y + size * 0.53, size * 0.20, size * 0.19, glassColor);
    DrawRectangle(x + size * 0.55, y + size * 0.53, size * 0.20, size * 0.19, glassColor);

    // wheels
    DrawCircle(x + size * 0.27, y + size * 0.22, size * 0.13, colors[BLACK]);
    DrawCircle(x + size * 0.75, y + size * 0.22, size * 0.13, colors[BLACK]);
    DrawCircle(x + size * 0.27, y + size * 0.22, size * 0.06, colors[SILVER]);
    DrawCircle(x + size * 0.75, y + size * 0.22, size * 0.06, colors[SILVER]);

    // taxi sign on the roof and the black and white stripe
    if (isTaxi) {
        DrawRectangle(x + size * 0.38, y + size * 0.78, size * 0.28, size * 0.16, colors[WHITE]);
        for (int i = 0; i < 6; i++) {
            float* squareColor = colors[WHITE];
            if (i % 2 == 0) {
                squareColor = colors[BLACK];
            }
            DrawRectangle(x + size * (0.12 + i * 0.13), y + size * 0.38, size * 0.13, size * 0.10, squareColor);
        }
    }
}

// stick figure
void drawPassenger(float x, float y) {
    float middle = x + CELL / 2;
    DrawCircle(middle, y + 25, 5, colors[BISQUE]);                      // head
    DrawLine(middle, y + 20, middle, y + 10, 3, colors[WHITE]);         // body
    DrawLine(middle - 7, y + 17, middle + 7, y + 17, 3, colors[WHITE]); // arms
    DrawLine(middle, y + 10, middle - 6, y + 2, 3, colors[WHITE]);      // legs
    DrawLine(middle, y + 10, middle + 6, y + 2, 3, colors[WHITE]);
}

void drawTree(float x, float y) {
    DrawRectangle(x + 13, y + 2, 7, 12, colors[SADDLE_BROWN]);
    DrawCircle(x + 10, y + 16, 7, treeColor);
    DrawCircle(x + 22, y + 16, 7, treeColor);
    DrawCircle(x + 16, y + 23, 8, treeColor);
}

void drawBox(float x, float y) {
    DrawRectangle(x + 5, y + 4, 23, 23, colors[PERU]);
    DrawRectangle(x + 14, y + 4, 5, 23, colors[BURLY_WOOD]);
    DrawLine(x + 5, y + 20, x + 27, y + 20, 2, colors[SADDLE_BROWN]);
}

// building with 4 small windows
// row and col decide the color and which lights are on
void drawBuilding(int row, int col) {
    float x = columnToX(col);
    float y = rowToY(row);
    // +1 because DrawRectangle leaves a small gap
    DrawRectangle(x, y, CELL + 1, CELL + 1, buildingColors[(row / 3 + col / 4) % BUILDING_COLOR_COUNT]);
    for (int i = 0; i < 4; i++) {
        float* color = windowColor;
        if ((row * 3 + col * 5 + i) % 3 == 0) {
            color = colors[BLACK];      // light off
        }
        DrawRectangle(x + 6 + (i % 2) * 13, y + 6 + (i / 2) * 13, 8, 8, color);
    }
}

void drawBoard() {
    DrawRectangle(BOARD_X, BOARD_Y, BOARD_SIZE * CELL + 1, BOARD_SIZE * CELL + 1, roadColor);
    for (int i = 0; i <= BOARD_SIZE; i++) {
        int distance = i * CELL;
        DrawLine(BOARD_X + distance, BOARD_Y, BOARD_X + distance, BOARD_Y + BOARD_SIZE * CELL, 1, roadLineColor);
        DrawLine(BOARD_X, BOARD_Y + distance, BOARD_X + BOARD_SIZE * CELL, BOARD_Y + distance, 1, roadLineColor);
    }

    if (hasPassenger) {
        float x = columnToX(destinationCol);
        float y = rowToY(destinationRow);
        DrawRectangle(x, y, CELL + 1, CELL + 1, destinationColor);
        DrawLine(x + 10, y + 5, x + 10, y + 27, 2, colors[WHITE]);      // flag
        DrawTriangle(x + 10, y + 27, x + 10, y + 16, x + 24, y + 21, colors[WHITE]);
    }

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (board[row][col] == BUILDING) {
                drawBuilding(row, col);
            } else if (board[row][col] == TREE) {
                drawTree(columnToX(col), rowToY(row));
            } else if (board[row][col] == BOX) {
                drawBox(columnToX(col), rowToY(row));
            }
        }
    }
}

// info on the right side
void drawPanel() {
    drawText(PANEL_X, 635, "RUSH HOUR", taxiYellow);
    drawText(PANEL_X, 600, "Driver: " + playerName, colors[WHITE]);

    // time like 2:05
    string seconds = Num2Str(secondsLeft % 60);
    if (secondsLeft % 60 < 10) {
        seconds = "0" + seconds;
    }
    float* timeColor = colors[WHITE];
    if (secondsLeft <= 20) {
        timeColor = colors[TOMATO];
    }
    drawText(PANEL_X, 560, "Time left: " + Num2Str(secondsLeft / 60) + ":" + seconds, timeColor);
    drawText(PANEL_X, 530, "Score: " + Num2Str(score) + " / " + Num2Str(WINNING_SCORE), colors[WHITE]);

    // score bar, full at 100 points
    int barWidth = 200 * score / WINNING_SCORE;
    barWidth = max(0, min(200, barWidth));
    DrawRectangle(PANEL_X, 505, 200, 14, roadColor);
    if (barWidth > 0) {
        DrawRectangle(PANEL_X, 505, barWidth, 14, destinationColor);
    }

    drawText(PANEL_X, 470, "Drop-offs: " + Num2Str(dropCount), colors[WHITE]);
    drawText(PANEL_X, 440, "Cars: " + Num2Str(carCount), colors[WHITE]);

    if (hasPassenger) {
        drawText(PANEL_X, 395, "Taxi: carrying 1", destinationColor);
    } else {
        drawText(PANEL_X, 395, "Taxi: empty", colors[SILVER]);
    }
    drawText(PANEL_X, 320, message, taxiYellow);

    drawText(PANEL_X, 150, "Arrow keys: drive", colors[SILVER]);
    drawText(PANEL_X, 120, "Space: pick up / drop", colors[SILVER]);
    drawText(PANEL_X, 90, "Esc: quit to menu", colors[SILVER]);
}

void drawGame() {
    drawBoard();
    for (int i = 0; i < passengerCount; i++) {
        drawPassenger(columnToX(passengers[i].col), rowToY(passengers[i].row));
    }
    for (int i = 0; i < carCount; i++) {
        drawCar(cars[i].x, cars[i].y, CELL, cars[i].color, false);
    }
    drawCar(taxi.x, taxi.y, CELL, taxi.color, true);
    drawPanel();
}

// buildings and road behind the menus
void drawSkyline() {
    for (int i = 0; i < 10; i++) {
        int x = i * 90;
        int height = 90 + (i * 53) % 100;       // so the heights are different
        DrawRectangle(x, 60, 86, height, buildingColors[i % BUILDING_COLOR_COUNT]);
        for (int y = 75; y < height + 40; y += 25) {
            for (int j = 0; j < 3; j++) {
                if ((i + j + y) % 4 != 0) {
                    DrawRectangle(x + 12 + j * 24, y, 13, 14, windowColor);
                }
            }
        }
    }
    DrawRectangle(0, 0, WINDOW_WIDTH + 1, 60, roadColor);
    for (int x = 10; x < WINDOW_WIDTH; x += 60) {
        DrawRectangle(x, 28, 30, 4, colors[WHITE]);
    }
}

void drawMenu() {
    drawSkyline();
    drawCar(300, 20, 90, taxiYellow, true);
    drawCar(520, 20, 90, taxiRed, true);
    drawTitle(530, "RUSH HOUR", taxiYellow);
    drawCenteredText(485, "Score 100 points in 3 minutes to win", colors[WHITE]);
    drawCenteredText(410, "1  -  Play", colors[WHITE]);
    drawCenteredText(375, "2  -  Leaderboard", colors[WHITE]);
    drawCenteredText(340, "Esc  -  Exit", colors[WHITE]);
}

// shows the top 5, y is where the list starts
void drawHighScores(float y) {
    if (highScoreNames[0] == "") {
        drawCenteredText(y, "No scores yet. Be the first!", colors[SILVER]);
    }
    for (int i = 0; i < HIGH_SCORE_COUNT; i++) {
        if (highScoreNames[i] != "") {
            drawText(320, y - i * 32, Num2Str(i + 1) + ".  " + highScoreNames[i], colors[WHITE]);
            drawText(550, y - i * 32, Num2Str(highScores[i]), taxiYellow);
        }
    }
}

void drawLeaderboard() {
    drawSkyline();
    drawTitle(530, "TOP 5", taxiYellow);
    drawHighScores(460);
    drawCenteredText(270, "Press Esc to go back", colors[SILVER]);
}

void drawChooseTaxi() {
    drawSkyline();
    drawTitle(530, "YOUR TAXI", taxiYellow);
    drawCar(200, 340, 140, taxiYellow, true);
    drawCar(560, 340, 140, taxiRed, true);
    drawText(205, 320, "1  -  Yellow (faster)", colors[WHITE]);
    drawText(570, 320, "2  -  Red (slower)", colors[WHITE]);
    drawCenteredText(270, "3  -  Choose for me", colors[WHITE]);
}

void drawEnterName() {
    drawSkyline();
    drawTitle(530, "YOUR NAME", taxiYellow);
    drawCar(380, 370, 140, taxi.color, true);
    drawCenteredText(335, playerName + "_", colors[WHITE]);
    drawCenteredText(270, "Type your name and press Enter", colors[SILVER]);
}

void drawGameOver() {
    drawSkyline();
    if (score >= WINNING_SCORE) {
        drawTitle(560, "YOU WIN!", destinationColor);
    } else {
        drawTitle(560, "TIME'S UP!", colors[TOMATO]);
    }
    drawCenteredText(515, playerName + ", you scored " + Num2Str(score) + " points", colors[WHITE]);
    drawHighScores(460);
    drawCenteredText(270, "Press Enter for the menu", colors[SILVER]);
}


// ----- keyboard helper functions -----

void chooseTaxi(bool isRed) {
    taxiIsRed = isRed;
    if (isRed) {
        taxi.color = taxiRed;
    } else {
        taxi.color = taxiYellow;
    }
    playerName = "";
    screen = ENTER_NAME;
}

void typeName(unsigned char key) {
    int length = playerName.length();
    if (key == 13) {                                // Enter
        if (length > 0) {
            startGame();
        }
    } else if (key == 8 || key == 127) {            // Backspace
        if (length > 0) {
            playerName = playerName.substr(0, length - 1);
        }
    } else if (key == ' ' && length == 0) {
        return;                                     // no spaces at the start
    } else if (key >= 32 && key <= 126 && length < MAX_NAME_LENGTH) {
        playerName += key;
    }
}

void goBack() {
    if (screen == MENU) {
        exit(0);
    }
    if (screen == PLAYING) {
        freeGameMemory();       // score is not saved if you quit
    }
    screen = MENU;
}

int arrowKeyToDirection(int key) {
    if (key == GLUT_KEY_UP)    return UP;
    if (key == GLUT_KEY_DOWN)  return DOWN;
    if (key == GLUT_KEY_LEFT)  return LEFT;
    if (key == GLUT_KEY_RIGHT) return RIGHT;
    return NO_DIRECTION;
}


// ============================================================
//  SetCanvasSize
//
//  Sets up the coordinate system for the game window.
//  After this call, positions go from (0,0) at the
//  bottom-left to (width-1, height-1) at the top-right.
//
//  You do NOT need to change this function.
// ============================================================
void SetCanvasSize(int width, int height) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);  // map pixels to screen coordinates
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}


// ============================================================
//  GameDisplay
//
//  This function is called automatically every frame to draw
//  everything on screen.
//
//  ORDER MATTERS: things drawn later appear on top of things
//  drawn earlier (like layers of paper).
// ============================================================
void GameDisplay() {

    // --- Set background color (Red, Green, Blue, Alpha) ---
    // All values are between 0.0 (dark) and 1.0 (bright).
    glClearColor(backgroundColor[0], backgroundColor[1], backgroundColor[2], 1.0);
    glClear(GL_COLOR_BUFFER_BIT);   // apply the background color

    // --- Draw the screen we are on ---
    if (screen == MENU)             drawMenu();
    else if (screen == LEADERBOARD) drawLeaderboard();
    else if (screen == CHOOSE_TAXI) drawChooseTaxi();
    else if (screen == ENTER_NAME)  drawEnterName();
    else if (screen == PLAYING)     drawGame();
    else if (screen == GAME_OVER)   drawGameOver();

    // Show everything on screen (do not remove this line)
    glutSwapBuffers();
}


// ============================================================
//  NonPrintableKeys
//
//  Called automatically when an arrow key (or similar
//  non-letter key) is pressed.
//
//  key  -> which key was pressed (e.g. GLUT_KEY_LEFT)
//  x, y -> mouse position when the key was pressed (pixels)
// ============================================================
void NonPrintableKeys(int key, int x, int y) {
    int direction = arrowKeyToDirection(key);
    if (screen == PLAYING && direction != NO_DIRECTION) {
        wantedDirection = direction;
        arrowKeyIsDown = true;
        arrowKeyWasUsed = false;
    }
}


// arrow key released
void arrowReleased(int key, int x, int y) {
    if (arrowKeyToDirection(key) == wantedDirection) {
        arrowKeyIsDown = false;
        // if it was a very quick tap the taxi hasn't moved yet, so keep the
        // direction and steerTaxi() will still move it one cell
        if (arrowKeyWasUsed) {
            wantedDirection = NO_DIRECTION;
        }
    }
}


// ============================================================
//  PrintableKeys
//
//  Called automatically when a regular key (a letter, number,
//  Enter, Escape, etc.) is pressed.
//
//  key  -> ASCII code of the key pressed
//  x, y -> mouse position when the key was pressed (pixels)
// ============================================================
void PrintableKeys(unsigned char key, int x, int y) {
    if (key == KEY_ESC) {
        goBack();
    } else if (screen == MENU) {
        if (key == '1') screen = CHOOSE_TAXI;
        if (key == '2') screen = LEADERBOARD;
    } else if (screen == CHOOSE_TAXI) {
        if (key == '1') chooseTaxi(false);
        if (key == '2') chooseTaxi(true);
        if (key == '3') chooseTaxi(randomBetween(0, 1) == 1);
    } else if (screen == ENTER_NAME) {
        typeName(key);
    } else if (screen == PLAYING) {
        if (key == ' ') handleSpacebar();
    } else if (screen == GAME_OVER) {
        if (key == 13) screen = MENU;
    }
}


// ============================================================
//  Timer
//
//  Called automatically every 20 ms, which is about 50 times
//  per second.
//
//  Moves everything and checks if the time is over.
//
//  Do NOT remove the glutTimerFunc call at the bottom –
//  it schedules the next Timer call.
// ============================================================
void Timer(int unused) {
    if (screen == PLAYING) {
        updateGame();

        int secondsPlayed = (glutGet(GLUT_ELAPSED_TIME) - startTime) / 1000;
        secondsLeft = GAME_SECONDS - secondsPlayed;
        if (secondsLeft <= 0) {
            finishGame();
        }
    }

    // Schedule the next Timer call (20 ms from now)
    glutTimerFunc(TICK_MS, Timer, 0);

    glutPostRedisplay();    // redraw the screen after each timer tick
}


// ============================================================
//  main
//
//  This is where the program starts.
//  It sets up the window and registers all the callback
//  functions above so the library knows which function to call
//  for drawing, key presses and the timer.
// ============================================================
int main(int argc, char* argv[]) {

    InitRandomizer();                              // seed the random number generator
    loadHighScores();

    glutInit(&argc, argv);                         // initialize the graphics library
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);  // use double-buffering for smooth animation
    glutInitWindowPosition(50, 20);                // position of the window on screen
    glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT); // size of the window in pixels
    glutCreateWindow("Rush Hour - Department of Computing"); // window title bar text
    SetCanvasSize(WINDOW_WIDTH, WINDOW_HEIGHT);    // set up the coordinate system

    // Tell the library which functions to call for each event:
    glutDisplayFunc(GameDisplay);           // draw the scene
    glutSpecialFunc(NonPrintableKeys);      // arrow keys, F-keys, etc.
    glutSpecialUpFunc(arrowReleased);       // arrow key released
    glutIgnoreKeyRepeat(1);                 // holding a key counts as one press
    glutKeyboardFunc(PrintableKeys);        // letters, numbers, Escape, etc.
    glutTimerFunc(TICK_MS, Timer, 0);       // start the timer (fires every 20 ms)

    // Hand control to the library – it will call our functions as needed.
    // This line never returns.
    glutMainLoop();

    return 0;
}
