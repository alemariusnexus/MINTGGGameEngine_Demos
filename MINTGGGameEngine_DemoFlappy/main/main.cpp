#include <MINTGGGameEngine.h>

LOG_USE_TAG("main")

enum GameObjectTag {
    TagBarrier = (1 << 0),
    TagPickupWiden = (1 << 1)
};

// MCP2300X IO EXPANDER
GPIODeviceMCP230XX ioExpander(1);

// PLAYER
GameObject player;

// TEXT
Text distText;
Text gameOverText;

// GRAVITY SIMULATION
GravitySimulator gravitySim;

// SPAWN TIMERS
timer_mstick_t nextBarrierSpawnTime;
timer_mstick_t nextPickupWidenSpawnTime;

// GAME STATE
bool gameOver = false;
timer_mstick_t widenEndTime = -1;

void spawnBarrier(float width, float thickness, float t) {
    float wallLength = 10000.0f;
    float screenHeight = game.getScreen().getHeight();
    float posX = game.display().getMainViewport()->getSceneOffset().x()+160;

    // Spawn upper part of the wall
    GameObject upperWall = GameObject::createRect (
        posX, t * (screenHeight - width),
        thickness, -wallLength,
        Color::BLACK);
    upperWall.setTag(TagBarrier);
    game.spawnObject(upperWall);

    // Spawn lower part of the wall
    GameObject lowerWall = GameObject::createRect (
        posX, width + (screenHeight - width) * t,
        thickness, 1000.0f,
        Color::BLACK);
    lowerWall.setTag(TagBarrier);
    game.spawnObject(lowerWall);
}

void spawnPickupWiden(float t)
{
    float screenHeight = game.getScreen().getHeight();
    float posX = game.display().getMainViewport()->getSceneOffset().x()+160;

    GameObject pickup = GameObject::createCircle(posX, t*screenHeight, 6, Color::GREEN);
    pickup.setTag(TagPickupWiden);
    game.spawnObject(pickup);
}

void startGame() {
    // (Re-)spawn player
    game.despawnObject(player);
    player = GameObject::createCircle(0, 10, 4, Color::BLUE);
    game.spawnObject(player);
    gravitySim.setGameObject(player);

    // Despawn all barriers and pickups (on restart)
    for (GameObject obj : game.getGameObjectsWithTag(TagBarrier | TagPickupWiden)) {
        game.despawnObject(obj);
    }

    // Reset player speed and gravity
    gravitySim.reset();

    // Set first spawn times
    nextBarrierSpawnTime = TimerGetTickcountMs() + 1000;
    nextPickupWidenSpawnTime = TimerGetTickcountMs() + game.randInt(5000, 15000);

    gameOver = false;
}

void gameSetup() {
    ioExpander.init();

    // Define buttons
    game.input().defineButton("up", 0, ioExpander);
    game.input().defineButton("down", 1, ioExpander);
    game.input().defineButton("left", 2, ioExpander);
    game.input().defineButton("right", 3, ioExpander);
    game.input().defineButton("a", 4, ioExpander);
    game.input().defineButton("b", 5, ioExpander);
    game.input().defineButton("start", 6, ioExpander);
    game.input().defineButton("joy", 7, ioExpander);

    // Start game, spawning player etc.
    startGame();

    // Distance text
    distText = Text(2, 2);
    game.addText(distText);

    // Game Over text
    gameOverText = Text(game.screen().getCenterX(), game.screen().getCenterY());
    gameOverText.setText("GAME\nOVER");
    gameOverText.setScale(2, 2);
    gameOverText.setColor(Color::RED);
    gameOverText.setAnchor(Text::Anchor::CenterCenter);
    gameOverText.setHAlign(Text::HAlign::Center);
    gameOverText.setVisible(false);
    game.addText(gameOverText);

    // Gravity simulation
    gravitySim.setGravity(Vec2(0.0f, 8.0f));
    gravitySim.setTerminalVelocity(3.0f);
}

void gameLoop(float dt) {
    // Get current timer (milliseconds since start)
    timer_mstick_t now = TimerGetTickcountMs();

    // Update distance text
    int distance = (int) (player.getX() / 10);
    distText.setText("Dist: "s + to_string(distance));

    if (gameOver) {
        gameOverText.setVisible(true);

        // Restart game
        if (game.input().isButtonPressedThisFrame("a")) {
            startGame();
        }
    } else {
        gameOverText.setVisible(false);

        // Jump
        if (game.input().isButtonPressedThisFrame("a")) {
            gravitySim.setVelocity(-3.0f);
        }

        // Spawn next barrier
        if (now >= nextBarrierSpawnTime) {
            // Width of the hole in the barrier
            float width;
            if (now < widenEndTime) {
                // Wider width
                width = game.randReal(30.0f, 90.0f);
            } else {
                // Normal width
                width = game.randReal(20.0f, 70.0f);
            }

            // Thickness of the barrier
            float thickness = game.randReal(3.0f, 20.0f);

            // Position of the barrier (in range 0.0 to 1.0)
            float t = game.randReal(0.0f, 1.0f);

            spawnBarrier(width, thickness, t);

            // Set next spawn time
            nextBarrierSpawnTime += game.randInt(500, 3000);
        }

        // TODO: Spawn widen-pickup

        // Simulate gravity
        gravitySim.simulate(dt);

        // Move player to the right
        float playerSpeed = 2.0f;
        player.move(playerSpeed, 0.0f);

        // Check if player is out of bounds
        if (    player.getY() < -player.getHeight()
            ||  player.getY() > game.screen().getHeight()
        ) {
            gameOver = true;
        }

        // Camera should move with the player
        game.display().getMainViewport()->setSceneOffset(player.getX() - 20, 0);

        // Despawn barriers and pickups on the left
        for (GameObject obj : game.getGameObjectsWithTag(TagBarrier | TagPickupWiden)) {
            if (obj.getX() < -50) {
                game.despawnObject(obj);
            }
        }
    }
}

void onCollision(const GameObjectCollision& coll) {
    if (coll.isInvolved(player)) {
        GameObject other = coll.getOther(player);

        if (other.hasTag(TagBarrier)) {
            gameOver = true;
        } else if (other.hasTag(TagPickupWiden)) {
            widenEndTime = TimerGetTickcountMs() + 10000;
            game.despawnObject(other);
        }
    }
}
