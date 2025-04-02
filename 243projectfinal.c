#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdint.h>


#define VGA_BASE 0xFF203020
#define STATUS_REG 0xFF20302C
#define SWITCHES_BASE 0xFF200040
#define KEY_BASE 0xFF200050
#define KEYBOARD_BASE 0xFF200100


#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define BITMAP_WIDTH 320
#define BITMAP_HEIGHT 240


#define CARD_WIDTH 40
#define CARD_HEIGHT 56
#define CARD_SPACING 10


#define NUMBERPLAYERS 2
#define MAXCARDSNUM 10
#define DEALER_Y 20
#define PLAYER_Y 160
#define CARD_DELAY 500  // Animation timing (in CPU cycles)


#define BLACK 0x0000
#define WHITE 0xFFFF
#define RED 0xF800
#define GREEN 0x07E0
#define BLUE 0x001F
#define DARKERGREEN 0x03E0
#define YELLOW 0xFFE0


// Card values
#define ACE 1
#define JACK 11
#define QUEEN 12
#define KING 13

// Card suits
#define HEARTS 0
#define DIAMONDS 1
#define CLUBS 2
#define SPADES 3

// state machine states
#define INITIAL 0
#define DEALING 1
#define PLAYER_STAGE 2
#define PLAYER_REVEAL 3
#define DEALER_REVEAL_CARD 4
#define EALER_HITTING 5
#define GAME_OVER 6
#define INTRO_SCREEN 7
#define WIN 8
#define LOSE 9
#define WIN_P1 10
#define WIN_P2 11


// Defining Structures for modularity and ease of coding later on
typedef struct {
    int value;       // Card face value (1-13)
    int suit;        // Card suit (0-3)
    bool faceUp;     // Visibility state
    bool isAce;      // flag for aces (can be 1 or 11)
    bool isFaceCard; // flag for face cards (all worth 10)
    int score;       // Blackjack point value
} Card;


typedef struct {
    Card cards[MAXCARDSNUM];
    int numCards;
    int x;           // X position for rendering
    bool isActive;   // Currently taking their turn
    int score;       // Current hand value
    bool busted;     // Exceeded 21 check
    bool blackjack;  // Dealt blackjack
    bool done;       // Finished their turn?
} Player;


const uint16_t intro_screen_data[BITMAP_WIDTH * BITMAP_HEIGHT] = {};
const uint16_t win_screen_p1_data[BITMAP_WIDTH * BITMAP_HEIGHT] = {};
const uint16_t win_screen_p2_data[BITMAP_WIDTH * BITMAP_HEIGHT] = {};
const uint16_t lose_screen_data[BITMAP_WIDTH * BITMAP_HEIGHT] = {};
const uint16_t game_screen[BITMAP_WIDTH * BITMAP_HEIGHT] = {};



void plot_pixel(int x, int y, short int line_color);
void draw_filled_rectangle(int x, int y, int width, int height, short int colour);
void draw_line(int x0, int y0, int x1, int y1, short int line_color);
int wait_for_vsync();
void clear_screen();
void display_bitmap(const uint16_t *bitmap_data);


void draw_heart(int x, int y, int size, short int color);
void draw_diamond(int x, int y, int size, short int color);
void draw_club(int x, int y, int size, short int color);
void draw_spade(int x, int y, int size, short int color);
void draw_card_suit(int x, int y, int suit, int size, short int color);
void draw_card_value(int x, int y, int value, short int color);
void draw_card(int x, int y, Card card);
void draw_large_number(int x, int y, int number, short int color, short int bgColor);


void draw_intro_screen();
void draw_win_screen_p1();
void draw_win_screen_p2();
void draw_lose_screen();
void draw_game_status();
void draw_scores();
void draw_dealer();
void draw_player(int playerIndex);
void draw_all_players();


void initialize_deck();
void shuffle_deck();
Card draw_card_from_deck();
void deal_card_to_player(int playerIndex);
void deal_card_to_dealer(bool faceUp);
void deal_initial_cards();


void initialize_game();
void update_game_state();
void calculate_score(Player *player);
void handle_aces(Player *player);
bool check_dealt_blackjack(Player *player);
void check_and_advance_player();
void advance_to_next_active_player();
void determine_game_outcome();
void add_delay();


int read_keyboard();



volatile int pixel_buffer_start;
short int Buffer1[240][512]; 
short int Buffer2[240][512];


int gameState = STATE_INTRO;
Player players[NUMBERPLAYERS];
Player dealer;
int currentPlayer = 0;
int dealerRevealTimer = 0;
int revealTimer = 0;
int playerRevealIndex = 0;


volatile int keyboard_data = 0;
volatile int prev_keyboard_data = 0;
volatile int key_pressed = 0;

Card deck[52];
int deckIndex = 0;
bool usedCards[52] = {false};


int main(void) {
    volatile int *pixel_ctrl_ptr = (int*) VGA_BASE;
    

    srand(time(NULL));
    
   // dbl buffering
    *(pixel_ctrl_ptr + 1) = (int) &Buffer1;
    wait_for_vsync();
    pixel_buffer_start = *pixel_ctrl_ptr;
    
    // Start with intro screen
    gameState = STATE_INTRO;
    *(pixel_ctrl_ptr + 1) = (int) &Buffer2;
    
    
    while (1) {
        // Process user input
        read_keyboard();
        
        // Update game logic depending on input
        update_game_state();
        
        // Render screen based con result
        switch (gameState) {
            case STATE_INTRO:
                draw_intro_screen();
                break;
                
            case STATE_WIN_P1:
                draw_win_screen_p1();
                break;
                
            case STATE_WIN_P2:
                draw_win_screen_p2();
                break;
                
            case STATE_LOSE:
                draw_lose_screen();
                break;
                
            default:

                display_bitmap(game_screen);
                draw_dealer();
                draw_all_players();
                draw_game_status();
                draw_scores();

            // game over handle results
                if (gameState == STATE_GAME_OVER) {
                    determine_game_outcome();
                }
                break;
        }
        
       
        wait_for_vsync();
        pixel_buffer_start = *(pixel_ctrl_ptr + 1);
    }
}


int read_keyboard() {
    volatile int *keyboard_ptr = (int *)KEYBOARD_BASE;
    int keyboard_status = *(keyboard_ptr);
    
// checks make and break - i.e. press and release
    if ((keyboard_status & 0x8000) && !(keyboard_status & 0x10000)) {
        int new_key_data = keyboard_status & 0xFF;
        
        // Only triggers on new keypresses to avoid key repeats
        if (new_key_data != keyboard_data || key_pressed == 0) {
            key_pressed = 1;
            prev_keyboard_data = keyboard_data;
            keyboard_data = new_key_data;
            return keyboard_data;
        }
    } else {
        
        key_pressed = 0;
    }
    
    return 0;
}


void update_game_state() {
    
    if (key_pressed && keyboard_data == 0x29) {
        // key restart game
        if (gameState == STATE_INTRO || 
            gameState == STATE_WIN_P1 || 
            gameState == STATE_WIN_P2 || 
            gameState == STATE_LOSE) {
            initialize_game();
            return;
        } 
        // Hit
        else if (gameState == STATE_PLAYER_TURN && !players[currentPlayer].done) {
            deal_card_to_player(currentPlayer);
            
            // If bust advance to next
            if (players[currentPlayer].score > 21) {
                players[currentPlayer].busted = true;
                players[currentPlayer].done = true;
                advance_to_next_active_player();
            } 
            // 21/blackjack -> auto stand
            else if (players[currentPlayer].score == 21) {
                players[currentPlayer].done = true;
                advance_to_next_active_player();
            }
            
            
            key_pressed = 0;
        }
    }
    

    if (key_pressed && keyboard_data == 0x1B) {
        // Restart from end screens - play again logic 
        if (gameState == STATE_WIN_P1 || 
            gameState == STATE_WIN_P2 || 
            gameState == STATE_LOSE) {
            initialize_game();
            return;
        } 
        // stand 
        else if (gameState == STATE_PLAYER_TURN && !players[currentPlayer].done) {
            players[currentPlayer].done = true;
            advance_to_next_active_player();
        } 
// play again logic
        else if (gameState == STATE_GAME_OVER) {
            initialize_game();
        }
    }
    

    if (gameState == STATE_DEALER_REVEAL) {
        dealerRevealTimer++;
        

        if (dealerRevealTimer > 8) {
            dealerRevealTimer = 0;
            

            bool found = false;
            for (int i = 0; i < dealer.numCards; i++) {
                if (!dealer.cards[i].faceUp) {
                    dealer.cards[i].faceUp = true;
                    calculate_score(&dealer);
                    found = true;
                    break;
                }
            }
            
            
            if (!found) {
                if (check_dealt_blackjack(&dealer)) {
                    dealer.blackjack = true;
                    gameState = STATE_GAME_OVER;
                } else if (dealer.score < 17) {
                    // Dealer must hit on 16 or less - casino rules (https://www.readybetgo.com/blackjack/strategy/soft-17-rule-2496.html)
                    gameState = STATE_DEALER_HITTING;
                } else {
                    gameState = STATE_GAME_OVER;
                }
            }
        }
    } 
    // Dealer hitting logic
    else if (gameState == STATE_DEALER_HITTING) {
        dealerRevealTimer++;
        

        if (dealerRevealTimer > 8) {
            dealerRevealTimer = 0;
            
            // Dealer must hit until 17 or higher (soft 17 logic)
            if (dealer.score < 17) {
                deal_card_to_dealer(true);
                
                // Check if dealer busted
                if (dealer.score > 21) {
                    dealer.busted = true;
                    gameState = STATE_GAME_OVER;
                }
            } else {
                // Dealer stands at 17 or higher
                gameState = STATE_GAME_OVER;
            }
        }
    }
}


void advance_to_next_active_player() {
// advance by making current player inactive
    players[currentPlayer].isActive = false;
    
// move to next player
    currentPlayer++;
    
    // Skip any players who already have blackjack or are done - veery important
    while (currentPlayer < NUMBERPLAYERS && 
           (players[currentPlayer].blackjack || players[currentPlayer].done)) {
        currentPlayer++;
    }
    
    // If all players have played, move to dealer phase
    if (currentPlayer >= NUMBERPLAYERS) {
        gameState = STATE_DEALER_REVEAL;
        dealer.isActive = true;
        dealerRevealTimer = 0;
    } else {
        // Else proceed to next player
        players[currentPlayer].isActive = true;
    }
}

// Game initialization 
void initialize_game() {

    initialize_deck();
    shuffle_deck();
    deckIndex = 0;
    
// dealer initialize
    dealer.numCards = 0;
    dealer.x = (SCREEN_WIDTH / 2) - (CARD_WIDTH / 2);
    dealer.isActive = false;
    dealer.score = 0;
    dealer.busted = false;
    dealer.blackjack = false;
    dealer.done = false;
    
 
    int player1_x = 85;  
    int player2_x = 200;
    
    // player 1 initialize
    players[0].numCards = 0;
    players[0].x = player1_x;
    players[0].isActive = false;
    players[0].score = 0;
    players[0].busted = false;
    players[0].blackjack = false;
    players[0].done = false;
    
    // player 2 initialize
    players[1].numCards = 0;
    players[1].x = player2_x;
    players[1].isActive = false;
    players[1].score = 0;
    players[1].busted = false;
    players[1].blackjack = false;
    players[1].done = false;
    
// dealing phase change
    gameState = STATE_DEALING;
    

    deal_initial_cards();
    
    // Find first player who doesn't have blackjack
    currentPlayer = 0;
    while (currentPlayer < NUMBERPLAYERS && players[currentPlayer].blackjack) {
        // Mark player with blackjack as done so it skips their turn once it gets to them
        players[currentPlayer].done = true;
        currentPlayer++;
    }
    
    // No blackjack -> play
    if (currentPlayer < NUMBERPLAYERS) {
        gameState = STATE_PLAYER_TURN;
        players[currentPlayer].isActive = true;
    } else {
        // if All players have blackjack, go straight to dealer phase
        gameState = STATE_DEALER_REVEAL;
        dealer.isActive = true;
        dealerRevealTimer = 0;
    }
}


void deal_initial_cards() {

    for (int i = 0; i < NUMBERPLAYERS; i++) {
        deal_card_to_player(i);
    }
    
// true and false in deal_card_to_dealer specifies whether card is faceup or down
    deal_card_to_dealer(true);
    

    for (int i = 0; i < NUMBERPLAYERS; i++) {
        deal_card_to_player(i);
        

        if (players[i].score == 21 && players[i].numCards == 2) {
            players[i].blackjack = true;
            players[i].done = true;
        }
    }
    

    deal_card_to_dealer(false);
}

// Generate the deck
void initialize_deck() {
    int index = 0;
    

    for (int value = 1; value <= 13; value++) {
        for (int suit = 0; suit < 4; suit++) {
            deck[index].value = value;
            deck[index].suit = suit;
            deck[index].faceUp = true;
            deck[index].isAce = (value == ACE);
            deck[index].isFaceCard = (value >= JACK && value <= KING);
            
            // Assign blackjack score values:
            // Ace = 11 (can later become 1 if needed)
            // Face cards (J,Q,K) = 10
            // Number cards = face value
            if (value == ACE) {
                deck[index].score = 11;
            } else if (value >= JACK) {
                deck[index].score = 10;
            } else {
                deck[index].score = value;
            }
            
            index++;
        }
    }
}

// Fisher_Yates algo - still pseudorandom, should use hardware based implementation -> LFSR etc.
void shuffle_deck() {
    for (int i = 51; i > 0; i--) {
        int j = rand() % (i + 1);
        // Swap cards i and j
        Card temp = deck[i];
        deck[i] = deck[j];
        deck[j] = temp;
    }
}


Card draw_card_from_deck() {
    Card drawnCard = deck[deckIndex];
    deckIndex++;
    return drawnCard;
}


void deal_card_to_player(int playerIndex) {
    if (players[playerIndex].numCards < MAXCARDSNUM) {
        Card newCard = draw_card_from_deck();
        newCard.faceUp = true;
        

        players[playerIndex].cards[players[playerIndex].numCards] = newCard;
        players[playerIndex].numCards++;
        

        calculate_score(&players[playerIndex]);
        
        // Bust check
        if (players[playerIndex].score > 21) {
            players[playerIndex].busted = true;
            players[playerIndex].done = true;
        }
        

        add_delay();
    }
}

void deal_card_to_dealer(bool faceUp) {
    if (dealer.numCards < MAXCARDSNUM) {
        Card newCard = draw_card_from_deck();
        newCard.faceUp = faceUp;
        
        // Add card to dealer
        dealer.cards[dealer.numCards] = newCard;
        dealer.numCards++;
        
        // Calculate score - which shld only include faceup cards
        calculate_score(&dealer);
        
 
        add_delay();
    }
}


void calculate_score(Player *player) {
    player->score = 0;
    int aces = 0;
    
    // add all non-ace cards
    for (int i = 0; i < player->numCards; i++) {
        // For dealer, only count face-up cards - so the score displayed doesnt show the face down card
        if (player == &dealer && !player->cards[i].faceUp) {
            continue;
        }
        
        if (!player->cards[i].isAce) {
            player->score += player->cards[i].score;
        } else {
            aces++;
        }
    }
    
    // logic to deal with aces 1/11
    for (int i = 0; i < aces; i++) {
        if (player->score + 11 <= 21) {
            player->score += 11;
        } else {
            player->score += 1;
        }
    }
}

// Recount aces with updated values - cuz originally dealt ace = 11, but could turn into 1 after
void handle_aces(Player *player) {
    calculate_score(player);
}

// Check if player was dealt blackjack
bool check_dealt_blackjack(Player *player) {
    return (player->numCards == 2 && player->score == 21);
}


void determine_game_outcome() {
    bool dealer_wins = true;
    

    for (int i = 0; i < NUMBERPLAYERS; i++) {

        if (!players[i].busted && 
            (players[i].blackjack && !dealer.blackjack ||
             dealer.busted ||
             players[i].score > dealer.score)) {
            

            dealer_wins = false;
            
            // Set win scrn depending on who won
            if (i == 0) {
                gameState = STATE_WIN_P1;
            } else {
                gameState = STATE_WIN_P2;
            }
            return;
        }
    }
    
    if (dealer_wins) {
        gameState = STATE_LOSE;
    }
}

// Add a short delay for animations + make it more realistic
void add_delay() {

    for (volatile int i = 0; i < CARD_DELAY; i++);
}


// Code credit for classmate who made an app to translate png to C
void display_bitmap(const uint16_t *bitmap_data) {
    for (int y = 0; y < BITMAP_HEIGHT; y++) {
        for (int x = 0; x < BITMAP_WIDTH; x++) {
            uint16_t color = bitmap_data[y * BITMAP_WIDTH + x];
            plot_pixel(x, y, color);
        }
    }
}


void draw_intro_screen() {
    display_bitmap(intro_screen_data);
}


void draw_win_screen_p1() {
    display_bitmap(win_screen_p1_data);
}


void draw_win_screen_p2() {
    display_bitmap(win_screen_p2_data);
}


void draw_lose_screen() {
    display_bitmap(lose_screen_data);
}


void draw_all_players() {
    for (int i = 0; i < NUMBERPLAYERS; i++) {
        draw_player(i);
    }
}


void draw_player(int playerIndex) {
    // Highlight active player
    if (players[playerIndex].isActive) {
        int height = CARD_HEIGHT + 10 + (players[playerIndex].numCards * 10);
        draw_filled_rectangle(players[playerIndex].x - 5, PLAYER_Y - (players[playerIndex].numCards * 10) - 5, 
                             CARD_WIDTH + 10 + (players[playerIndex].numCards * CARD_SPACING), 
                             height, YELLOW);
    }
    
    // Diagonal upward
    for (int i = 0; i < players[playerIndex].numCards; i++) {
        int cardX = players[playerIndex].x + (i * CARD_SPACING);
        int cardY = PLAYER_Y - (i * 10); // Move upward
        
        draw_card(cardX, cardY, players[playerIndex].cards[i]);
    }
    
    // Draw player label
    int textX = players[playerIndex].x + CARD_WIDTH/2 - 10;
    int textY = PLAYER_Y + CARD_HEIGHT + 10;
    

    draw_filled_rectangle(textX - 3, textY - 3, 26, 12, BLACK);
    draw_filled_rectangle(textX, textY, 20, 6, BLUE);
    
// "P"
    draw_line(textX + 3, textY, textX + 3, textY + 6, WHITE);
    draw_line(textX + 3, textY, textX + 7, textY, WHITE);
    draw_line(textX + 7, textY, textX + 7, textY + 3, WHITE);
    draw_line(textX + 3, textY + 3, textX + 7, textY + 3, WHITE);
    
    // Draw player number
    if (playerIndex == 0) {
        // "1"
        draw_line(textX + 10, textY, textX + 10, textY + 6, WHITE);
    } else {
        // "2"
        draw_line(textX + 10, textY, textX + 14, textY, WHITE);
        draw_line(textX + 14, textY, textX + 14, textY + 3, WHITE);
        draw_line(textX + 10, textY + 3, textX + 14, textY + 3, WHITE);
        draw_line(textX + 10, textY + 3, textX + 10, textY + 6, WHITE);
        draw_line(textX + 10, textY + 6, textX + 14, textY + 6, WHITE);
    }
}


void draw_dealer() {
  
    if (dealer.isActive) {
        int height = CARD_HEIGHT + 10 + (dealer.numCards * 10);
        draw_filled_rectangle(dealer.x - 5, DEALER_Y - (dealer.numCards * 10) - 5, 
                             CARD_WIDTH + 10 + (dealer.numCards * CARD_SPACING), 
                             height, YELLOW);
    }
    
    // diagonal upward pattern
    for (int i = 0; i < dealer.numCards; i++) {
        int cardX = dealer.x + (i * CARD_SPACING);
        int cardY = DEALER_Y - (i * 10); // Move upward
        
       
        if (!dealer.cards[i].faceUp) {
 
            draw_filled_rectangle(cardX, cardY, CARD_WIDTH, CARD_HEIGHT, BLUE);
            draw_line(cardX, cardY, cardX+CARD_WIDTH-1, cardY, BLACK);
            draw_line(cardX, cardY+CARD_HEIGHT-1, cardX+CARD_WIDTH-1, cardY+CARD_HEIGHT-1, BLACK);
            draw_line(cardX, cardY, cardX, cardY+CARD_HEIGHT-1, BLACK);
            draw_line(cardX+CARD_WIDTH-1, cardY, cardX+CARD_WIDTH-1, cardY+CARD_HEIGHT-1, BLACK);
        } else {
            draw_card(cardX, cardY, dealer.cards[i]);
        }
    }
}


void draw_scores() {
    // Calculate dealer's visible score - make sur it is only cards thats fsce up
    int dealer_visible_score = 0;
    int aces = 0;
    
    for (int i = 0; i < dealer.numCards; i++) {
        if (dealer.cards[i].faceUp) {
            if (dealer.cards[i].isAce) {
                aces++;
            } else {
                dealer_visible_score += dealer.cards[i].score;
            }
        }
    }
    
    // Handle aces with optimal values
    for (int i = 0; i < aces; i++) {
        if (dealer_visible_score + 11 <= 21) {
            dealer_visible_score += 11;
        } else {
            dealer_visible_score += 1;
        }
    }
    
    // Dealer score 
    int score_x = dealer.x - 60;
    int score_y = DEALER_Y + 5;
    
    // Color-coded backgrounds based on game state
    short int bgColor = BLACK;
    if (gameState == STATE_GAME_OVER || gameState == STATE_DEALER_HITTING) {
        if (dealer.busted) bgColor = RED;
        else if (dealer.blackjack) bgColor = GREEN;
    }
    if (dealer.isActive) bgColor = BLUE;
    
    // Draw score with border for visibility
    draw_filled_rectangle(score_x - 3, score_y - 3, 46, 56, WHITE);
    draw_filled_rectangle(score_x - 2, score_y - 2, 44, 54, bgColor);
    
    // Display dealer's visible score
    draw_large_number(score_x, score_y, dealer_visible_score, WHITE, bgColor);
    
    // Draw Player 1's score
    int p1_score_x = players[0].x - 50;
    int p1_score_y = PLAYER_Y + 5;
    
    short int p1_bgColor = BLACK;
    if (players[0].busted) p1_bgColor = RED;
    else if (players[0].blackjack) p1_bgColor = GREEN;
    else if (players[0].isActive) p1_bgColor = BLUE;
    
    draw_large_number(p1_score_x, p1_score_y, players[0].score, WHITE, p1_bgColor);
    
    // Draw Player 2's score
    int p2_score_x = players[1].x + CARD_WIDTH + 10;
    int p2_score_y = PLAYER_Y + 5;
    
    short int p2_bgColor = BLACK;
    if (players[1].busted) p2_bgColor = RED;
    else if (players[1].blackjack) p2_bgColor = GREEN;
    else if (players[1].isActive) p2_bgColor = BLUE;
    
    draw_large_number(p2_score_x, p2_score_y, players[1].score, WHITE, p2_bgColor);
}


void draw_game_status() {

    if (gameState == STATE_PLAYER_TURN) {

        // "Player X Turn" indicator
        int headerY = 5;
        draw_filled_rectangle(SCREEN_WIDTH/2 - 50, headerY, 100, 16, BLACK);
        
        // different colors for different players
        short int headerColor = (currentPlayer == 0) ? BLUE : GREEN;
        draw_filled_rectangle(SCREEN_WIDTH/2 - 45, headerY + 3, 90, 10, headerColor);
        
        // "P"
        int textX = SCREEN_WIDTH/2 - 35;
        draw_line(textX, headerY + 5, textX, headerY + 11, WHITE);
        draw_line(textX, headerY + 5, textX + 4, headerY + 5, WHITE);
        draw_line(textX + 4, headerY + 5, textX + 4, headerY + 8, WHITE);
        draw_line(textX, headerY + 8, textX + 4, headerY + 8, WHITE);
        
        // Draw player number
        if (currentPlayer == 0) {
            // Draw "1"
            draw_line(textX + 7, headerY + 5, textX + 7, headerY + 11, WHITE);
        } else {
            // Draw "2"
            draw_line(textX + 7, headerY + 5, textX + 11, headerY + 5, WHITE);
            draw_line(textX + 11, headerY + 5, textX + 11, headerY + 8, WHITE);
            draw_line(textX + 7, headerY + 8, textX + 11, headerY + 8, WHITE);
            draw_line(textX + 7, headerY + 8, textX + 7, headerY + 11, WHITE);
            draw_line(textX + 7, headerY + 11, textX + 11, headerY + 11, WHITE);
        }
        
        textX = SCREEN_WIDTH/2 - 10;
        
        // T
        draw_line(textX, headerY + 5, textX, headerY + 11, WHITE);
        draw_line(textX - 3, headerY + 5, textX + 3, headerY + 5, WHITE);
        
        // U
        textX += 8;
        draw_line(textX, headerY + 5, textX, headerY + 11, WHITE);
        draw_line(textX, headerY + 11, textX + 4, headerY + 11, WHITE);
        draw_line(textX + 4, headerY + 5, textX + 4, headerY + 11, WHITE);
        
        // R
        textX += 8;
        draw_line(textX, headerY + 5, textX, headerY + 11, WHITE);
        draw_line(textX, headerY + 5, textX + 4, headerY + 5, WHITE);
        draw_line(textX + 4, headerY + 5, textX + 4, headerY + 8, WHITE);
        draw_line(textX, headerY + 8, textX + 4, headerY + 8, WHITE);
        draw_line(textX, headerY + 8, textX + 4, headerY + 11, WHITE);
        
        // N
        textX += 8;
        draw_line(textX, headerY + 5, textX, headerY + 11, WHITE);
        draw_line(textX, headerY + 5, textX + 4, headerY + 11, WHITE);
        draw_line(textX + 4, headerY + 5, textX + 4, headerY + 11, WHITE);
    }
}

// Draw card
void draw_card(int x, int y, Card card) {
    // Red for hearts/diamonds, black for clubs/spades
    short int color = (card.suit == HEARTS || card.suit == DIAMONDS) ? RED : BLACK;
    
    // White card background
    draw_filled_rectangle(x, y, CARD_WIDTH, CARD_HEIGHT, WHITE);
    
    // Black card border
    draw_line(x, y, x+CARD_WIDTH-1, y, BLACK);
    draw_line(x, y+CARD_HEIGHT-1, x+CARD_WIDTH-1, y+CARD_HEIGHT-1, BLACK);
    draw_line(x, y, x, y+CARD_HEIGHT-1, BLACK);
    draw_line(x+CARD_WIDTH-1, y, x+CARD_WIDTH-1, y+CARD_HEIGHT-1, BLACK);
    
    // Card value in topleft 
    draw_card_value(x+3, y+3, card.value, color);
    
    // Main suit symbol in center
    int center_x = x + CARD_WIDTH/2;
    int center_y = y + CARD_HEIGHT/2;
    int main_size = 15;
    draw_card_suit(center_x, center_y, card.suit, main_size, color);
    
    draw_card_value(x+CARD_WIDTH-13, y+CARD_HEIGHT-10, card.value, color);
}



// heart
void draw_heart(int x, int y, int size, short int color) {
    // Heart shape pattern
    const char heart_pattern[15][15] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0},
        {0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0},
        {1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
        {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
        {0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
    };
    

    float scale = (float)size / 15.0;
    

    for (int row = 0; row < 15; row++) {
        for (int col = 0; col < 15; col++) {
            if (heart_pattern[row][col] == 1) {
                int start_x = x + (int)(col * scale); 
                int start_y = y + (int)(row * scale);
                int end_x = x + (int)((col + 1) * scale);
                int end_y = y + (int)((row + 1) * scale);
                
                // Fill the scaled area
                for (int i = start_x; i < end_x; i++) {
                    for (int j = start_y; j < end_y; j++) {
                        plot_pixel(i, j, color);
                    }
                }
            }
        }
    }
}

// diamond
void draw_diamond(int x, int y, int size, short int color) {
    // Diamond shape pattern
    const char diamond_pattern[21][21] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
        {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
    };
    

    float scale = (float)size / 21.0;
    

    for (int row = 0; row < 21; row++) {
        for (int col = 0; col < 21; col++) {
            if (diamond_pattern[row][col]) {
                int start_x = x + (int)(col * scale);
                int start_y = y + (int)(row * scale);
                int end_x = x + (int)((col + 1) * scale);
                int end_y = y + (int)((row + 1) * scale);

                // Fill the scaled area
                for (int i = start_x; i < end_x; i++) {
                    for (int j = start_y; j < end_y; j++) {
                        plot_pixel(i, j, color);
                    }
                }
            }
        }
    }
}

// club
void draw_club(int x, int y, int size, short int color) {
    // Club shape pattern
    const char club_pattern[21][21] = {
        {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
        {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}
    };
    

    float scale = (float)size / 21.0;
    
    for (int row = 0; row < 21; row++) {
        for (int col = 0; col < 21; col++) {
            if (club_pattern[row][col]) {
                int start_x = x + (int)(col * scale);
                int start_y = y + (int)(row * scale);
                int end_x = x + (int)((col + 1) * scale);
                int end_y = y + (int)((row + 1) * scale);
                
                for (int i = start_x; i < end_x; i++) {
                    for (int j = start_y; j < end_y; j++) {
                        plot_pixel(i, j, color);
                    }
                }
            }
        }
    }
}

// spade
void draw_spade(int x, int y, int size, short int color) {
    // Spade shape pattern
    const char spade_pattern[15][15] = {
        {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
        {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}
    };
    
    
    float scale = (float)size / 15.0;
    
    for (int row = 0; row < 15; row++) {
        for (int col = 0; col < 15; col++) {
            if (spade_pattern[row][col]) {
                int start_x = x + (int)(col * scale);
                int start_y = y + (int)(row * scale);
                int end_x = x + (int)((col + 1) * scale);
                int end_y = y + (int)((row + 1) * scale);
                
                for (int i = start_x; i < end_x; i++) {
                    for (int j = start_y; j < end_y; j++) {
                        plot_pixel(i, j, color);
                    }
                }
            }
        }
    }
}

// draw card suit with size adjustment cuz each suit has different size reqs
void draw_card_suit(int x, int y, int suit, int size, short int color) {
    int adjusted_size;
    
    switch(suit) {
        case HEARTS:
            adjusted_size = size;
            draw_heart(x - size/2, y - size/2, adjusted_size, color);
            break;
        case DIAMONDS:
            adjusted_size = size * 4/3;  // Diamonds need to be wider
            draw_diamond(x - adjusted_size/2, y - adjusted_size/2, adjusted_size, color);
            break;
        case CLUBS:
            adjusted_size = size * 5/4;  // Clubs need to be larger
            draw_club(x - adjusted_size/2, y - adjusted_size/2, adjusted_size, color);
            break;
        case SPADES:
            adjusted_size = size;
            draw_spade(x - size/2, y - size/2, adjusted_size, color);
            break;
    }
}

// Draw value of card
void draw_card_value(int x, int y, int value, short int color) {
    int scale = 1;
    
    switch(value) {
        case ACE:
            // 'A'
            draw_line(x, y+3*scale, x+2*scale, y, color);
            draw_line(x+2*scale, y, x+4*scale, y+3*scale, color);
            draw_line(x+1*scale, y+2*scale, x+3*scale, y+2*scale, color);
            break;
            
        case 2:
            // '2'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x+3*scale, y, x+3*scale, y+2*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x, y+2*scale, x, y+4*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 3:
            // '3'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x+3*scale, y, x+3*scale, y+4*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 4:
            // '4'
            draw_line(x, y, x, y+2*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x+3*scale, y, x+3*scale, y+4*scale, color);
            break;
            
        case 5:
            // '5'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x, y, x, y+2*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x+3*scale, y+2*scale, x+3*scale, y+4*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 6:
            // '6'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x, y, x, y+4*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x+3*scale, y+2*scale, x+3*scale, y+4*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 7:
            // '7'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x+3*scale, y, x+3*scale, y+4*scale, color);
            break;
            
        case 8:
            // '8'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x, y, x, y+4*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x+3*scale, y, x+3*scale, y+4*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 9:
            // '9'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x, y, x, y+2*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y+2*scale, color);
            draw_line(x+3*scale, y, x+3*scale, y+4*scale, color);
            draw_line(x, y+4*scale, x+3*scale, y+4*scale, color);
            break;
            
        case 10:
            // '10' 
            draw_line(x, y, x, y+4*scale, color);
            draw_line(x+2*scale, y, x+4*scale, y, color);
            draw_line(x+2*scale, y, x+2*scale, y+4*scale, color);
            draw_line(x+4*scale, y, x+4*scale, y+4*scale, color);
            draw_line(x+2*scale, y+4*scale, x+4*scale, y+4*scale, color);
            break;
            
        case JACK:
            // 'J'
            draw_line(x+2*scale, y, x+2*scale, y+3*scale, color);
            draw_line(x, y+3*scale, x+2*scale, y+3*scale, color);
            break;
            
        case QUEEN:
            // 'Q'
            draw_line(x, y, x+3*scale, y, color);
            draw_line(x, y, x, y+3*scale, color);
            draw_line(x+3*scale, y, x+3*scale, y+3*scale, color);
            draw_line(x, y+3*scale, x+3*scale, y+3*scale, color);
            draw_line(x+2*scale, y+2*scale, x+4*scale, y+4*scale, color);
            break;
            
        case KING:
            // 'K'
            draw_line(x, y, x, y+4*scale, color);
            draw_line(x, y+2*scale, x+3*scale, y, color);
            draw_line(x, y+2*scale, x+3*scale, y+4*scale, color);
            break;
    }
}

// large number display cuz we got space nwow
void draw_large_number(int x, int y, int number, short int color, short int bgColor) {
    
    draw_filled_rectangle(x, y, 40, 50, bgColor);
    
    // Convert number to digits
    int tens = number / 10;
    int ones = number % 10;
    
   
    int scale = 3;
    

    if (tens > 0) {
        int tensX = x + 5;
        int tensY = y + 10;
        
        switch(tens) {
            case 1:
                // "1"
                draw_line(tensX + scale, tensY, tensX + scale, tensY + 4*scale, color);
                break;
            case 2:
                // "2"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX, tensY + 2*scale, tensX, tensY + 4*scale, color);        
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 3:
                // "3"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 4*scale, color); 
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 4:
                //"4"
                draw_line(tensX, tensY, tensX, tensY + 2*scale, color);                   
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 5:
                //"5"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX, tensY, tensX, tensY + 2*scale, color);                   
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX + 3*scale, tensY + 2*scale, tensX + 3*scale, tensY + 4*scale, color); 
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 6:
                // "6"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX, tensY, tensX, tensY + 4*scale, color);                  
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX + 3*scale, tensY + 2*scale, tensX + 3*scale, tensY + 4*scale, color); 
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 7:
                // "7"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 8:
                //"8"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX, tensY, tensX, tensY + 4*scale, color);                  
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 4*scale, color); 
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
            case 9:
                // "9"
                draw_line(tensX, tensY, tensX + 3*scale, tensY, color);                  
                draw_line(tensX, tensY, tensX, tensY + 2*scale, color);                   
                draw_line(tensX + 3*scale, tensY, tensX + 3*scale, tensY + 4*scale, color); 
                draw_line(tensX, tensY + 2*scale, tensX + 3*scale, tensY + 2*scale, color); 
                draw_line(tensX, tensY + 4*scale, tensX + 3*scale, tensY + 4*scale, color); 
                break;
        }
    }
    
    // ones digit
    int onesX = (tens > 0) ? x + 20 : x + 15;
    int onesY = y + 10;
    
    switch(ones) {
        case 0:
            // "0"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX, onesY, onesX, onesY + 4*scale, color);                  
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 1:
            // 1"
            draw_line(onesX + scale, onesY, onesX + scale, onesY + 4*scale, color);
            break;
        case 2:
            // "2"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX, onesY + 2*scale, onesX, onesY + 4*scale, color);        
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 3:
            // "3"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 4:
            // "4"
            draw_line(onesX, onesY, onesX, onesY + 2*scale, color);                   
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 5:
            // "5"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX, onesY, onesX, onesY + 2*scale, color);                   
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX + 3*scale, onesY + 2*scale, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 6:
            // "6"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX, onesY, onesX, onesY + 4*scale, color);                  
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX + 3*scale, onesY + 2*scale, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 7:
            // "7"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 8:
            // "8"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                  
            draw_line(onesX, onesY, onesX, onesY + 4*scale, color);                  
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color); 
            break;
        case 9:
            // "9"
            draw_line(onesX, onesY, onesX + 3*scale, onesY, color);                 
            draw_line(onesX, onesY, onesX, onesY + 2*scale, color);                 
            draw_line(onesX + 3*scale, onesY, onesX + 3*scale, onesY + 4*scale, color); 
            draw_line(onesX, onesY + 2*scale, onesX + 3*scale, onesY + 2*scale, color); 
            draw_line(onesX, onesY + 4*scale, onesX + 3*scale, onesY + 4*scale, color);
            break;
    }
}



void plot_pixel(int x, int y, short int line_color) {
    if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
        volatile short int *one_pixel_address;
        one_pixel_address = (volatile short int *)(pixel_buffer_start + (y << 10) + (x << 1));
        *one_pixel_address = line_color;
    }
}


void draw_filled_rectangle(int x, int y, int width, int height, short int colour) {
    for (int j = y; j < y + height && j < SCREEN_HEIGHT; j++) {
        for (int i = x; i < x + width && i < SCREEN_WIDTH; i++) {
            if (i >= 0 && j >= 0) {
                plot_pixel(i, j, colour);
            }
        }
    }
}


void draw_line(int x0, int y0, int x1, int y1, short int line_color) {
    int temp, y_step;
    bool is_steep = abs(y1 - y0) > abs(x1 - x0);
    

    if (is_steep) {
        temp = x0; x0 = y0; y0 = temp;
        temp = x1; x1 = y1; y1 = temp;
    }

    if (x0 > x1) {
        temp = x0; x0 = x1; x1 = temp;
        temp = y0; y0 = y1; y1 = temp;
    }

    int deltax = x1 - x0;
    int deltay = abs(y1 - y0);
    int error = -(deltax / 2);
    int y = y0;
    

    if (y0 < y1) {
        y_step = 1;
    } else {
        y_step = -1;
    }

    for (int x = x0; x <= x1; x++) {
        if (is_steep) {
            plot_pixel(y, x, line_color);
        } else {
            plot_pixel(x, y, line_color);
        }
        error = error + deltay;
        if (error >= 0) {
            y = y + y_step;
            error = error - deltax;
        }
    }
}

int wait_for_vsync() {
    volatile int *pixel_ctrl_ptr = (int *)VGA_BASE;
    volatile int *status = (int *)STATUS_REG;

    *pixel_ctrl_ptr = 1;

    while ((*status & 0x01) != 0) {
    }
    
    return 0;
}


void clear_screen() {
    draw_filled_rectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, DARK_GREEN);
}


// TO be added in future:
    /*
    1. Betting
    2. Double Down + Splitting
    3. Better AI dealer logic -> using data analysis methods
    4. Animated dealing -> from a deck of cards
    */