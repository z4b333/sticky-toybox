// microSD, for the one question that decides whether this device can ever be a
// reader: does the card work while sharing the display's SPI bus?
//
// It is the least-verified thing in the project and the only one a book format
// depends on. A .tbk page is 48,000 bytes and internal flash holds about a
// hundred of them, so a volume has to come off a card or not at all.
//
// Nothing in the firmware uses this yet. It exists so the service screen can
// ask, and so the answer is a line on a screen rather than an opinion.
#pragma once
#include <Arduino.h>

namespace sdcard {

struct Report {
  bool mounted = false;
  uint64_t sizeMb = 0;
  int files = 0;         // entries in the root, capped at what we bother counting
  bool readOk = false;   // a real read of a real file came back
  uint32_t readKbPerSec = 0;
  bool panelSurvived = false;  // the panel still answered afterwards
  const char* failedAt = "not tried";
  const char* note = "";  // how the mount was won, when it was not first-try
};

// Mounts, measures, reads, and then checks the panel is still there.
//
// The last step is the point. Two devices on one bus fail in a way that looks
// like neither of them is broken: the card reads perfectly, the panel stops
// answering, and the next refresh silently does nothing. Asking the panel
// afterwards is the difference between "SD works" and "SD works and costs you
// the screen".
Report probe();

// Wallpapers. Pre-converted 480x800 .tbi files, made on a PC with
// tools/make_tbi.py, sitting in the card's root or in /wallpapers. The card is
// powered for exactly as long as each call runs and the panel is re-initialised
// afterwards, so the caller must follow either one with a full refresh.
//
// list fills bare file names and returns the count, or -1 when no card
// mounted. take copies one of those files into LittleFS at destPath and
// validates the size on the way; a wrong-sized file is refused, not truncated.
int listTbi(char names[][40], int max);
bool takeTbi(const char* name, const char* destPath);

// EPUBs. Listing borrows the bus for one
// call, an open EPUB holds it for the whole reading session, and epubClose()
// powers the card down and re-initialises the panel. The file field is the
// book's ABSOLUTE card path ("/books/x.epub") because that exact string names
// the book's folder (book_store.h) and the pre-v2 position folders.
struct EpubMeta {
  // 128, not 64: real release filenames run long ("Classroom of the Elite
  // Volume 01 Seven Seas..." is 60 bytes WITH the /books/ prefix), and a
  // truncated path fails to open with no visible reason.
  char file[128];
  char title[61];  // d75: 60, as the reader's list holds (was 40, cut long names)
  bool cont = false;  // a progress file exists for it
  bool synced = false;  // synced with Readest/KOReader at least once (book folder's "synced")
  // Where the reader stopped, in the book's own terms -- read from the small
  // sidecar Toybox writes beside the position when it closes a book. It is
  // written rather than derived because neither number can be worked out
  // here: the progress file holds a SPINE index, and a spine counts the
  // cover, the title page and the copyright page as items, so spine 4 is
  // chapter 2 of the actual book. Only something holding the table of
  // contents can say which chapter that is, and the reader is holding it at
  // exactly the moment it closes.
  //
  // An empty name means no chapter note: a position written by a Toybox older
  // than the note. The shelf says nothing rather than guessing.
  //
  // A NAME and not a number, because the number cannot be made true: the
  // contents list of a real release opens with "Cover", so its second row is
  // the book's Chapter 1, and there is no arithmetic that turns a row index
  // into what the publisher printed at the top of the page.
  char place[41] = {};     // the chapter's own name, as its contents row spells it
  uint16_t page = 0;       // 1-based page within that chapter
  uint16_t pageCount = 0;  // pages in it, 0 when unknown
};
int epubList(EpubMeta* out, int max, const char* dir);  // -1: no card

bool epubOpen(const char* path);
int epubRead(uint32_t pos, void* dst, uint32_t n);
uint32_t epubSize();
void epubClose();

// The card's own folders under /books, which the readers show as series.
// Only folders holding at least one file of `ext` come back, each with how
// many -- a series with no books of this reader's kind is not a place the
// reader should let anyone walk into.
struct ShelfFolder {
  char name[64];
  uint16_t count = 0;
};
int shelfFolders(ShelfFolder* out, int max, const char* ext);

// Small files the reader keeps about a book, valid only while an EPUB
// session holds the bus. writeFileAtomic makes the directories, writes a
// .tmp, and renames over -- an interrupted write leaves the old file whole.
int readFileAt(const char* path, void* dst, int max);
bool writeFileAtomic(const char* path, const void* data, int n);

// Is any session -- a book, an epub, the phone -- currently holding the bus?
bool busHeld();

// A shelf session: the card powered for as long as a list is on screen, so
// moving between folders is a partial refresh rather than a full one. See the
// long note in sdcard.cpp. Nested claims are refused; whoever opened it closes
// it.
bool browseOpen();
void browseClose();
// Is a browse session already up? Whoever opened one owns it: closing
// somebody else's takes the bus out from under a shelf that is still listing.
bool browsing();
#ifdef TOYBOX_HOST
bool hostBrowsing();  // for the guards: is the shelf holding the card?
#endif

// Does this exact path exist on the card? Borrows the bus if nothing holds it
// (same 150 ms cost and full-refresh-afterwards rule as readWhole).
bool exists(const char* path);

// BMP pictures -- the source format the CrossPoint/CrossInk/Xteink family
// trades sleep art and covers in, so one card can serve every firmware.
//
// readBmpGray parses any plain BMP (1/2/4/8/24/32 bpp, palette read rather
// than assumed) and box-averages it, aspect-fit on white, into `gray`:
// 480x800 bytes of luminance, portrait. Borrows the bus if nothing holds it.
bool readBmpGray(const char* path, uint8_t* gray);
// A .bmp from the wallpaper folders, dithered and stored in flash: levels 2
// writes a 1-bit .tbi file at destPath, levels 4 the 2bpp grey file the lock
// screen paints. Same claim-per-call bus rule as takeTbi.
bool takeBmp(const char* name, const char* destPath, int levels);
// d30: a small 1-bit picture of a card wallpaper (.bmp or .tbi) for the
// wallpaper grid -- w x h, rows MSB first, a set bit is black, greys
// dithered. False when the file could not be read.
bool thumbByName(const char* name, uint8_t* out, int w, int h);
// The sleeping panel's picture, the way matcha does it: /sleep.bmp if it
// exists, else a RANDOM .bmp out of /.sleep (or /sleep), into `gray` as
// above. One bus claim for the whole pick-and-parse. False when the card is
// out or offers nothing.
bool sleepArtGray(uint8_t* gray);

// Recipes: .json files in /recipes (schema.org Recipe JSON-LD, saved from a
// website or written by hand). Bare names, 63 bytes plus the NUL; -1 when no
// card answered. Same claim-per-call bus rule as listTbi. Reading one back
// is readWhole("/recipes/<name>").
int listJson(char names[][64], int max);

// Text a person typed, sitting in a folder on the card: notes as .md or .txt,
// decks as .tsv, .csv or .txt. Bare names, 63 bytes plus the NUL; -1 when no
// card answered, 0 when the folder is missing or holds nothing of the kind.
// Same claim-per-call bus rule as listJson. Read one back with
// readWhole("<dir>/<name>"). Files are skipped if empty or over 256 KB.
int listText(const char* dir, char names[][64], int max);

// --- fonts, in CrossInk's on-card layout --------------------------------------
// Families are folders under /.fonts (their preferred root -- hidden, so a
// desktop does not show it) or /fonts (the visible one), each holding one
// .cpfont file per size. Both roots are searched, in that order, because a
// card may have been filled by either firmware or by hand.
//
// -1 from either means no card answered, which is different from a card with
// no fonts on it: one is worth saying out loud and the other is just an empty
// list.
inline constexpr int FONT_NAME_LEN = 32;
inline constexpr int FONT_FILE_LEN = 48;
int fontFamilies(char names[][FONT_NAME_LEN], int max);
int fontFiles(const char* family, char names[][FONT_FILE_LEN], int max);
// Where one of those files actually is, so nothing above has to remember which
// root it came from. False when it is on neither.
bool fontPath(const char* family, const char* file, char* out, int cap);
// How big a file is, without reading it -- the caller has to allocate before
// it reads, and a font is megabytes. -1 when there is no such file.
int fileSize(const char* path);

// A file on the card written a piece at a time, for anything too big to
// assemble in RAM first. Only valid while something already holds the bus;
// the cover builder streams into this while a book is being opened.
bool streamOpen(const char* path);
bool streamWrite(const uint8_t* data, uint32_t n);
bool streamClose(bool keep);
// The device's own files, moved and removed -- also only while the bus is
// held. moveFile makes the destination's folders and replaces what is there;
// removeDir takes an empty folder only.
bool moveFile(const char* from, const char* to);
// Part of a big file, for the SD update: n bytes at offset into dst, the
// count read back (0 at the end, -1 on error). Keeps the file open between
// calls; readAtClose() lets it go. Only while the bus is held.
int readAt(const char* path, uint32_t offset, void* dst, int n);
void readAtClose();
bool removeFile(const char* path);
bool removeDir(const char* path);

#ifdef TOYBOX_HOST
// Test hook: make the next streamClose(true) fail, so the harness can walk
// the path a full card takes without a card.
void hostFailNextStreamClose();
// Test hooks for files the OWNER puts on the card -- a cover beside a book.
// The harness needs to put one there and then read back what the device made
// of it, which is the whole of what a sidecar cover is.
void hostPutCardFile(const char* path, const void* data, int n);
// A file beside a book, planted with no session open: "another firmware left
// this here". Bypasses the bus rule the real calls now obey.
void hostPlantSide(const char* path, const void* data, int n);
void hostSetCrossRoots(bool on);  // the fake card grows a /Read shelf
void hostAddBook(const char* path);  // one more book (the fixture zip) on the fake card
void hostClearBooks();
bool hostHasBook(const char* path);
void hostDumpSides();
int hostReadSide(const char* path, void* dst, int max);
int hostCardFileSize(const char* path);
// Moving, removing and looking for files as another build left them, with no
// session open -- the per-book folder migration's "before".
bool hostCardMove(const char* from, const char* to);
bool hostCardRemove(const char* path);
bool hostCardHasPrefix(const char* prefix);
// Every file under `prefix`, from both stores; how many went.
int hostCardRemovePrefix(const char* prefix);
// What readFileAt has handed back since the last reset, so a guard can measure
// what opening something costs the card.
uint32_t hostBytesRead();
void hostResetBytesRead();
#endif

// Reads a whole file. If nothing holds the bus this claims it for the read
// and gives it back -- which re-initialises the panel, so the caller's next
// paint must be a full one. Returns bytes read, or -1.
int readWhole(const char* path, void* dst, int max);
// n bytes from `off`, same bus rules. For anything too big to want whole.
int readSlice(const char* path, uint32_t off, void* dst, int n);

// --- managing the card from a phone -----------------------------------------
// The card is the only place books live, and until now the only way to put one
// there was to take it out. This is the same bus discipline as a reading
// session -- claim, work, release, panel re-initialised on the way out -- but
// driven by HTTP handlers instead of taps, so the claim is held across a whole
// burst of phone activity rather than per file.
//
// Every path here is absolute and comes back out of mgrList exactly as the
// phone must send it in again. Writes take a folder and a BARE name, which the
// device joins itself: a phone cannot talk its way out of /books that way.
struct FileEntry {
  char path[128];
  uint32_t size = 0;
};
inline constexpr int MGR_MAX_FILES = 64;

bool mgrOpen();   // claim the bus for a session; false when no card mounts
void mgrClose();  // release it -- the caller's next paint must be full
bool mgrHolding();
int mgrList(FileEntry* out, int max);  // -1 when the session is not open
// d52 (owner): one managed folder ("/books", "/" for the root) and its count,
// for the phone's folder view.
int mgrListIn(const char* dir, FileEntry* out, int max);
int mgrCount(const char* dir);
bool mgrDelete(const char* path);
bool mgrRename(const char* path, const char* bareName);
// Streaming upload: open, feed chunks as they arrive off the socket, close.
// mgrWriteClose(false) throws the partial file away, which is what a dropped
// connection deserves -- half a book is worse than no book.
bool mgrWriteOpen(const char* dir, const char* bareName);
bool mgrWriteChunk(const uint8_t* data, uint32_t n);
bool mgrWriteClose(bool keep);
uint32_t mgrFreeMb();
// d44: is there a file at this path (inside the managed folders)?
bool mgrExists(const char* path);

}  // namespace sdcard
