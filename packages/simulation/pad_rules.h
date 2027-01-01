/* pad_rules.h -- PARENA stdlib/shankpit/pad_rules.prn (scripts/gen_pad_rules.sh): a controller where there is something to choose. Read it there. */
#ifndef SHANKPIT_PAD_RULES_H
#define SHANKPIT_PAD_RULES_H
/* what is in front */
int pad_play(void); int pad_list(void); int pad_front(void); int pad_cards(void); int pad_end(void); int pad_shop(void); int pad_lift(void); int pad_snug(void); int pad_runs(void);
int pad_player(void); int pad_words(void); int pad_text(void); int pad_bind(void); int pad_wait(void); int pad_phone(void); int pad_web(void); int pad_again(void); int pad_screens(void);
/* what a button is that no letter is */
int pad_code_up(void); int pad_code_down(void); int pad_code_left(void); int pad_code_right(void); int pad_code_page_up(void); int pad_code_page_down(void); int pad_code_take(void);
int pad_code_chapter_back(void); int pad_code_chapter_on(void); int pad_code_last_gun(void); int pad_code_next_gun(void); int pad_code_camera(void); int pad_code_do(void);
int pad_dir(int button);                                     /* 1 up, 2 down, 3 left, 4 right, 0 */
int pad_key(int screen, int button, int snug);               /* 0: nothing here, the game may have it */
int pad_stick_moves(int screen);
int pad_stick_dir(int x_permille, int y_permille, int was);
int pad_repeat_ms(int n);
int pad_takes(int screen, int up_for_ms);
int pad_trigger_button(int pulled);                          /* thousandths: a trigger as a button, for a cabinet's game */
int pad_light_start(int screen, int n, int at);
int pad_light_move(int screen, int at, int n, int dir);
int pad_front_down(int sel, int tiles, int langs, int cols, int dx, int dy);
int pad_front_up(int tiles, int langs, int cols, int dx, int dy);
#endif
