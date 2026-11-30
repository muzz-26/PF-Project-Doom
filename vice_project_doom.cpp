#include <iostream>
#include <fstream>
#include <cmath>
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <SFML/Window.hpp>

using namespace sf;
using namespace std;

int screen_x = 1136;
int screen_y = 896;

void display_level(RenderWindow& window, char**lvl, Texture& bgTex,Sprite& bgSprite,Texture& blockTexture,Sprite& blockSprite, const int height, const int width, const int cell_size)
{
	window.draw(bgSprite);

	for (int i = 0; i < height; i += 1)
	{
		for (int j = 0; j < width; j += 1)
		{

			if (lvl[i][j] == '#')
			{
				blockSprite.setPosition(j * cell_size, i * cell_size);
				window.draw(blockSprite);
			}
		}
	}

}

// Returns true if the pixel (x, y) is inside a solid block ('#').
// Outside the left/right/top of the level is "empty" (the screen clamp in main handles the sides),
// below the bottom of the level counts as solid so the player can never fall out of the array.
bool is_solid(char** lvl, float x, float y, const int cell_size, const int height, const int width)
{
	if (x < 0 || y < 0 || x >= width * cell_size)
	{
		return false;
	}
	if (y >= height * cell_size)
	{
		return true;
	}
	return lvl[(int)y / cell_size][(int)x / cell_size] == '#';
}

// Vertical movement + gravity + collision with the TOP and BOTTOM of blocks.
// Falling: the player lands on top of a block (feet snap to the block's top edge).
// Jumping: the player bumps his head on the bottom of a block and starts falling.
// Three points (left, middle, right) are checked, so he can stand on the edge of a block.
void player_gravity(char** lvl, float& offset_y, float& velocityY, bool& onGround, const float& gravity, float& terminal_Velocity, float& player_x, float& player_y, const int cell_size, int& Pheight, int& Pwidth, const int height, const int width)
{
	offset_y = player_y + velocityY;   // where we want to be next frame

	float leftX = player_x + 1;
	float midX = player_x + Pwidth / 2;
	float rightX = player_x + Pwidth - 1;

	if (velocityY >= 0)
	{
		// falling (or standing): check under the feet
		float feetY = offset_y + Pheight;

		if (is_solid(lvl, leftX, feetY, cell_size, height, width) ||
			is_solid(lvl, midX, feetY, cell_size, height, width) ||
			is_solid(lvl, rightX, feetY, cell_size, height, width))
		{
			int row = (int)feetY / cell_size;
			player_y = row * cell_size - Pheight;   // stand exactly on top of the block
			velocityY = 0;
			onGround = true;
		}
		else
		{
			player_y = offset_y;
			onGround = false;
		}
	}
	else
	{
		// moving up: check above the head
		float headY = offset_y;

		if (is_solid(lvl, leftX, headY, cell_size, height, width) ||
			is_solid(lvl, midX, headY, cell_size, height, width) ||
			is_solid(lvl, rightX, headY, cell_size, height, width))
		{
			int row = (int)headY / cell_size;
			player_y = (row + 1) * cell_size;       // stop just under the block
			velocityY = 0;                          // head bump: start falling
		}
		else
		{
			player_y = offset_y;
		}
		onGround = false;
	}

	if (!onGround)
	{
		velocityY += gravity;
		if (velocityY >= terminal_Velocity) velocityY = terminal_Velocity;
	}
}

// Horizontal movement + collision with the LEFT and RIGHT sides of blocks.
// dx is how far we want to move (negative = left). If a block is in the way,
// the player is placed right next to it instead of walking into it.
// The side is checked at the top, middle and just above the feet
// (so the floor we stand on is not mistaken for a wall).
void player_move_x(char** lvl, float& player_x, float player_y, float dx, const int cell_size, int& Pheight, int& Pwidth, const int height, const int width)
{
	if (dx == 0)
	{
		return;
	}

	float newX = player_x + dx;
	float edgeX = (dx > 0) ? newX + Pwidth - 1 : newX;   // the edge we are moving towards

	float topY = player_y + 1;
	float midY = player_y + Pheight / 2;
	float botY = player_y + Pheight - 1;

	if (is_solid(lvl, edgeX, topY, cell_size, height, width) ||
		is_solid(lvl, edgeX, midY, cell_size, height, width) ||
		is_solid(lvl, edgeX, botY, cell_size, height, width))
	{
		int col = (int)edgeX / cell_size;
		if (dx > 0)
		{
			player_x = col * cell_size - Pwidth;   // touching the left side of the block
		}
		else
		{
			player_x = (col + 1) * cell_size;      // touching the right side of the block
		}
	}
	else
	{
		player_x = newX;
	}
}

// Builds a horizontal platform of '#' tiles inside the level array.
// row      : which row of the level (0 = top)
// startCol : first column of the platform
// endCol   : last column of the platform (included)
// height/width are the level size, used so we never write outside the array
void platform(char** lvl, int row, int startCol, int endCol, const int height, const int width)
{
	if (row < 0 || row >= height)
	{
		return;
	}

	for (int j = startCol; j <= endCol; j += 1)
	{
		if (j >= 0 && j < width)
		{
			lvl[row][j] = '#';
		}
	}
}

// Fills one screen (one level array) with the ground and its own platforms.
// Every screen keeps columns 0-1 and 16-17 free (except the ground) so the player
// never appears inside a block when the screen flips.
// Platforms are 3 rows apart and have a 1-column gap, so each one can be jumped onto from the last.
void build_screen(char** lvl, int screenNo, const int height, const int width)
{
	platform(lvl, 13, 0, width - 1, height, width);   // ground (same on every screen)

	if (screenNo == 0)   // screen 1: climb up to the left, then right, then left
	{
		platform(lvl, 10, 2, 5, height, width);
		platform(lvl, 7, 7, 10, height, width);
		platform(lvl, 4, 12, 15, height, width);
	}
	else if (screenNo == 1)   // screen 2: stairs going up to the right
	{
		platform(lvl, 10, 12, 15, height, width);
		platform(lvl, 7, 7, 10, height, width);
		platform(lvl, 4, 2, 5, height, width);
	}
	else if (screenNo == 2)   // screen 3: a high middle platform between two low ones
	{
		platform(lvl, 10, 2, 5, height, width);
		platform(lvl, 7, 7, 11, height, width);
		platform(lvl, 10, 13, 16, height, width);
	}
	else if (screenNo == 3)   // screen 4: stairs going up to the left
	{
		platform(lvl, 10, 10, 14, height, width);
		platform(lvl, 7, 3, 8, height, width);
		platform(lvl, 4, 10, 15, height, width);
	}
}

// Flip-screen scrolling: when the player touches the right edge of the screen the next
// screen is shown and he appears at the far left; the left edge goes back to the previous one.
// On the first screen (left edge) and the last screen (right edge) he just stops at the edge.
// This only changes currentScreen and player_x, main then picks the new level array.
void screen_flip(int& currentScreen, const int totalScreens, float& player_x, const int Pwidth)
{
	if (player_x + Pwidth > screen_x)          // went past the right edge
	{
		if (currentScreen < totalScreens - 1)
		{
			currentScreen += 1;
			player_x = 0;
		}
		else
		{
			player_x = screen_x - Pwidth;
		}
	}
	else if (player_x < 0)                     // went past the left edge
	{
		if (currentScreen > 0)
		{
			currentScreen -= 1;
			player_x = screen_x - Pwidth;
		}
		else
		{
			player_x = 0;
		}
	}
}

// Loading screen: dark background, game title, a progress bar that fills up,
// then "PRESS ENTER TO START". Returns true when the player starts the game,
// false if the window was closed or ESC was pressed.
bool load_screen(RenderWindow& window, Sprite& bgSprite)
{
	// font: put any .ttf at Data/font.ttf, otherwise we try the common WSL/Linux one.
	// If no font is found the screen still works, just without text.
	Font font;
	bool hasFont = font.loadFromFile("Data/font.ttf") ||
		font.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");

	// dark layer over the background so the text is readable
	RectangleShape overlay(Vector2f((float)screen_x, (float)screen_y));
	overlay.setFillColor(Color(0, 0, 0, 170));

	// progress bar (outline + fill)
	const float barW = 600;
	const float barH = 30;
	const float barX = (screen_x - barW) / 2;
	const float barY = screen_y * 0.7f;

	RectangleShape barBack(Vector2f(barW, barH));
	barBack.setPosition(barX, barY);
	barBack.setFillColor(Color(30, 30, 30));
	barBack.setOutlineThickness(3);
	barBack.setOutlineColor(Color::White);

	RectangleShape barFill(Vector2f(0, barH));
	barFill.setPosition(barX, barY);
	barFill.setFillColor(Color(63, 191, 255));

	// texts
	Text title("VICE: PROJECT DOOM", font, 64);
	title.setFillColor(Color(255, 80, 40));
	title.setPosition((screen_x - title.getLocalBounds().width) / 2, screen_y * 0.3f);

	Text status("", font, 28);
	status.setFillColor(Color::White);

	const float loadTime = 3.0f;   // seconds the bar takes to fill
	Clock clock;
	Event ev;

	while (window.isOpen())
	{
		while (window.pollEvent(ev))
		{
			if (ev.type == Event::Closed)
			{
				window.close();
				return false;
			}
			if (ev.type == Event::KeyPressed)
			{
				if (ev.key.code == Keyboard::Escape)
				{
					window.close();
					return false;
				}
				// ENTER only works once loading is finished
				if (ev.key.code == Keyboard::Return && clock.getElapsedTime().asSeconds() >= loadTime)
				{
					return true;
				}
			}
		}

		float t = clock.getElapsedTime().asSeconds();
		float progress = t / loadTime;
		if (progress > 1) progress = 1;

		barFill.setSize(Vector2f(barW * progress, barH));

		if (progress < 1)
		{
			status.setString("LOADING... " + to_string((int)(progress * 100)) + "%");
		}
		else
		{
			status.setString("PRESS ENTER TO START");
		}
		status.setPosition((screen_x - status.getLocalBounds().width) / 2, barY + 50);

		window.clear();
		window.draw(bgSprite);
		window.draw(overlay);
		window.draw(barBack);
		window.draw(barFill);
		if (hasFont)
		{
			window.draw(title);
			// blink the start message once loading is done
			if (progress < 1 || ((int)(t * 2) % 2 == 0))
			{
				window.draw(status);
			}
		}
		window.display();
	}

	return false;
}


int main()
{

	RenderWindow window(VideoMode(screen_x, screen_y), "VICE: Project Doom", Style::Resize);
	window.setVerticalSyncEnabled(true);
	window.setFramerateLimit(60);
	window.setKeyRepeatEnabled(false);   // holding a key sends only ONE KeyPressed event (needed for the crouch toggle)

	//level specifics
	const int cell_size = 64;
	const int height = 14;
	const int width = 18;
	char** lvl;

	//level and background textures and sprites
	Texture bgTex;
	Sprite bgSprite;
	Texture blockTexture;
	Sprite blockSprite;


	bgTex.loadFromFile("Data/bg.png");
	bgSprite.setTexture(bgTex);
	bgSprite.setPosition(0,0);

	blockTexture.loadFromFile("Data/H_bridge_tile.png");
	blockSprite.setTexture(blockTexture);

	//show the loading screen first (returns false if the window was closed)
	if (!load_screen(window, bgSprite))
	{
		return 0;
	}

	//Music initialisation
	Music lvlMusic;

	lvlMusic.openFromFile("Data/mus.ogg");
	lvlMusic.setVolume(20);
	lvlMusic.play();
	lvlMusic.setLoop(true);

	//player data
	float player_x =0;
	float player_y = 60;

	const float gravity = 1;

	Texture PlayerTexture;
	Sprite PlayerSprite;

	bool onGround = false;

	float offset_y = 0;
	float velocityY = 0;

	float terminal_Velocity = 20;
	const float jumpSpeed = 22;   // jump power (was 17). Bigger = higher jump

	int PlayerHeight = 96;
	int PlayerWidth = 54;

	
	
	// Detective Hart spritesheet: the sheet has a solid blue-grey background,
	// so we turn that colour transparent before making the texture.
	Image heartImg;
	heartImg.loadFromFile("Data/detectivehart.png");
	heartImg.createMaskFromColor(Color(84, 109, 142));
	PlayerTexture.loadFromImage(heartImg);
	PlayerSprite.setTexture(PlayerTexture);

	// Run animation frames (x, y, width, height) taken from the top row of the sheet.
	// Every frame's feet sit on the same line, so we anchor the sprite at its feet.
	const int runFrameCount = 6;
	IntRect runFrames[runFrameCount] = {
		IntRect(16, 10, 15, 33),
		IntRect(50, 13, 23, 30),
		IntRect(89, 12, 13, 31),
		IntRect(114, 13, 23, 30),
		IntRect(150, 12, 13, 31),
		IntRect(179, 9, 17, 34)
	};
	int currentFrame = 0;     // which frame is showing
	int frameTimer = 0;       // counts game frames
	const int frameDelay = 6; // change picture every 6 game frames (smaller = faster)
	bool facingRight = true;
	bool isMoving = false;

	// Crouch frames (second row of the sheet). They end on the same feet line as the run frames.
	const int crouchFrameCount = 5;
	IntRect crouchFrames[crouchFrameCount] = {
		IntRect(14, 74, 18, 22),
		IntRect(46, 73, 24, 23),
		IntRect(84, 72, 19, 24),
		IntRect(116, 72, 23, 24),
		IntRect(152, 71, 17, 25)
	};
	bool isCrouching = false;
	const int standHeight = 96;    // collision height standing
	const int crouchHeight = 72;   // collision height crouching (about 24 px sprite x 3)


	//creating the 4 screens (each one is its own level array)
	const int totalScreens = 4;
	char** levels[totalScreens];
	int currentScreen = 0;

	for (int n = 0; n < totalScreens; n += 1)
	{
		levels[n] = new char* [height];
		for (int i = 0; i < height; i += 1)
		{
			levels[n][i] = new char[width];
			for (int j = 0; j < width; j += 1)
			{
				levels[n][i][j] = ' ';   // start with an empty level (new char[] gives garbage otherwise)
			}
		}
		build_screen(levels[n], n, height, width);   // ground + platforms of this screen
	}

	lvl = levels[currentScreen];   // lvl always points to the screen being shown

	Event ev;
	//main loop
	while (window.isOpen())
	{

		while (window.pollEvent(ev))
		{
			if (ev.type == Event::Closed)
			{
				window.close();
			}

			if (ev.type == Event::KeyPressed)
			{
				// DOWN (or S) toggles crouch: 1st press = crouch, 2nd press = stand up
				if (ev.key.code == Keyboard::Down)
				{
					if (!isCrouching)
					{
						if (onGround)   // can only crouch while standing on something
						{
							isCrouching = true;
							player_y += standHeight - crouchHeight;   // shorter box, feet stay in place
							PlayerHeight = crouchHeight;
							currentFrame = 0;
						}
					}
					else
					{
						// stand up only if there is room above the head
						float newTop = player_y - (standHeight - crouchHeight);
						if (!is_solid(lvl, player_x + 1, newTop, cell_size, height, width) &&
							!is_solid(lvl, player_x + PlayerWidth / 2, newTop, cell_size, height, width) &&
							!is_solid(lvl, player_x + PlayerWidth - 1, newTop, cell_size, height, width))
						{
							isCrouching = false;
							player_y = newTop;
							PlayerHeight = standHeight;
							currentFrame = 0;
						}
					}
				}
			}

		}


		
		if (Keyboard::isKeyPressed(Keyboard::Escape))
		{
			window.close();
		}
		// test: move left and right
isMoving = false;
float dx = 0;   // how far we want to move this frame
if (Keyboard::isKeyPressed(Keyboard::Right))
{
    dx += 5;
    facingRight = true;
    isMoving = true;
}
if (Keyboard::isKeyPressed(Keyboard::Left))
{
    dx -= 5;
    facingRight = false;
    isMoving = true;
}
player_move_x(lvl, player_x, player_y, dx, cell_size, PlayerHeight, PlayerWidth, height, width);

// flip to the next/previous screen when the player reaches the left or right edge
screen_flip(currentScreen, totalScreens, player_x, PlayerWidth);
lvl = levels[currentScreen];
// jump with W, Up arrow or Space, only when standing on the ground
if (onGround && !isCrouching && ( Keyboard::isKeyPressed(Keyboard::Up) || Keyboard::isKeyPressed(Keyboard::Space)))
{
    velocityY = -jumpSpeed;
}

		window.clear();

		display_level(window, lvl, bgTex, bgSprite, blockTexture, blockSprite, height, width, cell_size);
		player_gravity(lvl,offset_y,velocityY,onGround,gravity,terminal_Velocity, player_x, player_y, cell_size, PlayerHeight, PlayerWidth, height, width);
		// --- animation ---
		// pick the frame set: crouch frames while crouching, run frames otherwise
		IntRect* frames = isCrouching ? crouchFrames : runFrames;
		int frameCount = isCrouching ? crouchFrameCount : runFrameCount;

		if (isMoving)
		{
			frameTimer++;
			if (frameTimer >= frameDelay)
			{
				frameTimer = 0;
				currentFrame = (currentFrame + 1) % frameCount;
			}
		}
		else
		{
			currentFrame = 0;   // standing/crouching still = first frame
			frameTimer = 0;
		}

		PlayerSprite.setTextureRect(frames[currentFrame]);
		// origin = bottom-centre of the current frame (feet), so size changes don't make him jump
		PlayerSprite.setOrigin(frames[currentFrame].width / 2.f, (float)frames[currentFrame].height);
		// scale 3, negative x scale flips him to face left
		PlayerSprite.setScale(facingRight ? 3.f : -3.f, 3.f);
		// put feet at the bottom-centre of the collision box
		PlayerSprite.setPosition(player_x + PlayerWidth / 2.f, player_y + PlayerHeight);
		window.draw(PlayerSprite);
		
		window.display();
	}

	//stopping music and deleting level array
	lvlMusic.stop();
	for (int n = 0; n < totalScreens; n++)
	{
		for (int i = 0; i < height; i++)
		{
			delete[] levels[n][i];
		}
		delete[] levels[n];
	}

	return 0;
}