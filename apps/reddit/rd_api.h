#pragma once
// REDDIT: the private RSS (Atom) feeds of the user's Reddit account: the saved posts and comments, the
// inbox. No Reddit app and no approval: the user copies the private RSS addresses of the account (old.reddit.com >
// preferences > RSS feeds) to the board page /app/reddit. (Reddit refused new API apps: the Responsible Builder Policy.)
#include <stdbool.h>
#include <stdint.h>

#define RD_TITLE 320
#define RD_SUB   40
typedef struct {
    char name[16];     // the id: t3_abc (a post), t1_xyz (a comment), t4_ (a message)
    char sub[RD_SUB];  // the subreddit (no "r/"), "" = none
    char author[32];   // (no "/u/")
    char title[RD_TITLE];
    char domain[48];  // a link post: the host of the link
    uint8_t kind;     // RK_POST, RK_COMMENT, RK_MSG
    uint8_t media;    // RM_NONE, RM_IMAGE, RM_VIDEO, RM_LINK, RM_GALLERY
    int32_t created;  // UTC s (the time of the entry)
    char *text;       // the plain text (in the pool of the list), "" = none
} rd_item_t;
enum {
    RK_POST = 1,
    RK_COMMENT,
    RK_MSG
};
enum {
    RM_NONE,
    RM_IMAGE,
    RM_VIDEO,
    RM_LINK,
    RM_GALLERY
};

// one feed (a private RSS address of the account; old.reddit.com becomes www.reddit.com): up to max entries, as the
// feed gives them (the newest first); the texts go into pool. The count, -1 = a fault (rd_err)
int rd_feed(const char *url, rd_item_t *out, int max, char *pool, int pool_n, volatile bool *cancel);
const char *rd_err(void);
// the buffer of the answers (PSRAM, made at the first call)
void rd_free_buf(void);
// (the tests) the HTML of a post (no XML escapes any more) -> plain text
void rd_html_text(const char *html, char *out, int max);
// (the tests) an Atom feed in buf -> the entries
int rd_parse(const char *buf, int n, rd_item_t *out, int max, char *pool, int pool_n);
