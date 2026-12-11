#include <ncurses.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>
#include <fstream>
#include <sstream>

using namespace std;

enum ColorId { C_RED = 1, C_PURPLE, C_YELLOW, C_GREEN, C_CYAN, C_BLUE, C_WHITE };

struct Unit {
    string name, role;
    int hp, maxHp;
    int energy, maxEnergy;
    int shield;
    int dotDmg, dotTurns;

    bool alive() const { return hp > 0; }
    bool dying() const { return hp > 0 && hp * 100 < maxHp * 30; }
    bool ultReady() const { return hp > 0 && energy >= maxEnergy; }
};

vector<Unit> party;
Unit enemy;
int skillPoints;
int roundNo;
string turnText;
bool phase2;
int curTurn;
int enemyType = 0;
string eLabel;
bool enemyStunned = false;
int animFrame = 0;

int difficulty = 1;
const char* diffName[3] = {"MUDAH", "NORMAL", "SULIT"};
const double diffHpMul[3] = {0.7, 1.0, 1.35};
const double diffDmgMul[3] = {0.7, 1.0, 1.3};
const int diffStartSP[3] = {5, 3, 2};
const int diffColor[3] = {C_GREEN, C_YELLOW, C_RED};
const int rainbow[6] = {C_RED, C_YELLOW, C_GREEN, C_CYAN, C_BLUE, C_PURPLE};
vector<string> logLines;

const char* SCORE_FILE = "skor.txt";

int rnd(int a, int b) { return a + rand() % (b - a + 1); }

void addLog(const string& s) {
    logLines.push_back(s);
    if (logLines.size() > 4) logLines.erase(logLines.begin());
}

void initColors() {
    start_color();
    use_default_colors();
    init_pair(C_RED, COLOR_RED, -1);
    init_pair(C_PURPLE, COLOR_MAGENTA, -1);
    init_pair(C_YELLOW, COLOR_YELLOW, -1);
    init_pair(C_GREEN, COLOR_GREEN, -1);
    init_pair(C_CYAN, COLOR_CYAN, -1);
    init_pair(C_BLUE, COLOR_BLUE, -1);
    init_pair(C_WHITE, COLOR_WHITE, -1);
}

void drawStars() {
    int h, w;
    getmaxyx(stdscr, h, w);
    for (int i = 0; i < 80; i++) {
        int speed = 1 + (i % 3);
        int y = (i * 7 + 3) % h;
        int base = (i * 37 + 11) % w;
        int x = ((base - animFrame * speed / 3) % w + w) % w;
        int tw = (animFrame / 4 + i) % 6;
        char ch = speed == 1 ? '.' : (speed == 2 ? '+' : '*');
        int col = tw == 0 ? C_WHITE : (i % 2 ? C_CYAN : C_BLUE);
        int extra = tw == 0 ? A_BOLD : (speed == 1 ? A_DIM : 0);
        attron(COLOR_PAIR(col) | extra);
        mvaddch(y, x, ch);
        attroff(COLOR_PAIR(col) | A_BOLD | A_DIM);
    }
}

void drawRainbowText(int y, int x, const string& t) {
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == ' ') continue;
        int col = rainbow[(i + animFrame / 2) % 6];
        int bold = ((int)i + animFrame / 2) % 8 < 4 ? A_BOLD : 0;
        attron(COLOR_PAIR(col) | bold);
        mvaddch(y, x + (int)i, t[i]);
        attroff(COLOR_PAIR(col) | A_BOLD);
    }
}

void drawSparkleLine(int y, int x, int len) {
    int spot = animFrame % (len + 8) - 4;
    for (int i = 0; i < len; i++) {
        char ch = '-';
        int col = C_BLUE;
        int extra = A_DIM;
        int d = abs(i - spot);
        if (d == 0) { ch = '*'; col = C_WHITE; extra = A_BOLD; }
        else if (d == 1) { ch = '+'; col = C_CYAN; extra = A_BOLD; }
        else if (d == 2) { ch = '='; col = C_CYAN; extra = 0; }
        attron(COLOR_PAIR(col) | extra);
        mvaddch(y, x + i, ch);
        attroff(COLOR_PAIR(col) | A_BOLD | A_DIM);
    }
}

void drawTrain() {
    int h, w;
    getmaxyx(stdscr, h, w);
    string train = "<=[]=[]=[]=[o>";
    int len = train.size();
    int y = min(h - 3, 21);
    int pos = (animFrame * 2) % (w + len + 10) - len;
    for (int i = 0; i < len; i++) {
        int x = pos + i;
        if (x < 0 || x >= w) continue;
        int col = (i == len - 1 || i == len - 2) ? C_YELLOW : (i % 4 < 2 ? C_CYAN : C_WHITE);
        attron(COLOR_PAIR(col) | A_BOLD);
        mvaddch(y, x, train[i]);
        attroff(COLOR_PAIR(col) | A_BOLD);
    }
    for (int i = 1; i <= 5; i++) {
        int x = pos - i;
        if (x < 0 || x >= w) continue;
        attron(COLOR_PAIR(C_WHITE) | A_DIM);
        mvaddch(y - (i > 2 ? 1 : 0), x, i % 2 ? 'o' : '.');
        attroff(COLOR_PAIR(C_WHITE) | A_DIM);
    }
    for (int x = 0; x < w - 1; x++) {
        int col = ((x + animFrame) % 6 < 3) ? C_YELLOW : C_RED;
        attron(COLOR_PAIR(col) | A_DIM);
        mvaddch(y + 1, x, (x % 2) ? '=' : '-');
        attroff(COLOR_PAIR(col) | A_DIM);
    }
}

void drawBanner(int w) {
    string t = "S T A R   R A I L   R P G";
    int x = (w - (int)t.size()) / 2;
    drawSparkleLine(3, x - 4, (int)t.size() + 8);
    drawRainbowText(4, x, t);
    drawSparkleLine(5, x - 4, (int)t.size() + 8);
    attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    mvaddch(4, x - 4, '<');
    mvaddch(4, x - 3, '{');
    mvaddch(4, x + (int)t.size() + 2, '}');
    mvaddch(4, x + (int)t.size() + 3, '>');
    attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
}

void hpBar(int y, int x, int hp, int maxHp, int width) {
    int filled = hp * width / maxHp;
    if (hp > 0 && filled == 0) filled = 1;
    int pct = hp * 100 / maxHp;
    int col = pct > 60 ? C_GREEN : (pct > 30 ? C_YELLOW : C_RED);
    mvaddch(y, x, '[');
    attron(COLOR_PAIR(col) | A_BOLD);
    for (int i = 0; i < width; i++) {
        if (i < filled) addch('#');
    }
    attroff(COLOR_PAIR(col) | A_BOLD);
    attron(A_DIM);
    for (int i = filled; i < width; i++) addch('-');
    attroff(A_DIM);
    addch(']');
    attron(COLOR_PAIR(col));
    printw(" %3d/%d", hp, maxHp);
    attroff(COLOR_PAIR(col));
}

void drawName(const Unit& u, int y, int x, bool isEnemy, bool active) {
    bool aura = !isEnemy && u.ultReady();
    int color = 0;
    if (u.dying()) color = isEnemy ? C_PURPLE : C_RED;

    move(y, x);
    if (aura) {
        attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
        printw("<{");
        attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
    } else if (active) {
        attron(COLOR_PAIR(C_CYAN) | A_BOLD);
        printw("> ");
        attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
    } else {
        printw("  ");
    }

    if (!u.alive()) attron(A_DIM);
    if (color) attron(COLOR_PAIR(color) | A_BOLD);
    else if (aura) attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    else if (active) attron(COLOR_PAIR(C_CYAN) | A_BOLD);
    else if (isEnemy) attron(COLOR_PAIR(C_RED) | A_BOLD);
    else attron(COLOR_PAIR(C_WHITE));
    printw("%-12s", u.name.c_str());
    attrset(A_NORMAL);

    if (aura) {
        attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
        printw("}>");
        attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
    } else {
        printw("  ");
    }
}

int logColor(const string& s) {
    if (s.find("ULTIMATE") != string::npos) return C_YELLOW;
    if (s.find("FASE 2") != string::npos || s.find("MENGAMUK") != string::npos) return C_PURPLE;
    if (s.find("HANCUR") != string::npos || s.find("terhuyung") != string::npos) return C_CYAN;
    if (s.find("Bleed") != string::npos) return C_GREEN;
    if (s.find("menyembuhkan") != string::npos) return C_GREEN;
    if (s.find("Voidranger:") == 0 || s.find("Irontomb:") == 0) return C_RED;
    if (s.find("tidak cukup") != string::npos || s.find("belum penuh") != string::npos) return C_RED;
    return C_WHITE;
}

void menuLine(int y, const string& text, int color, bool bold) {
    if (text.empty()) return;
    attron(COLOR_PAIR(color) | (bold ? A_BOLD : 0));
    mvprintw(y, 2, "%s", text.c_str());
    attroff(COLOR_PAIR(color) | A_BOLD);
}

void drawScreen(int active, const string& menuText1 = "", const string& menuText2 = "",
                const string& menuText3 = "") {
    erase();

    attron(COLOR_PAIR(C_CYAN) | A_BOLD);
    mvprintw(0, 2, "=============== STAR RAIL RPG ===============");
    attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
    attron(COLOR_PAIR(diffColor[difficulty]) | A_BOLD);
    mvprintw(0, 50, "[%s]", diffName[difficulty]);
    attroff(COLOR_PAIR(diffColor[difficulty]) | A_BOLD);
    attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    mvprintw(1, 2, "RONDE %d | GILIRAN: %s", roundNo, turnText.c_str());
    attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);

    drawName(enemy, 3, 2, true, false);
    if (enemy.dotTurns > 0) {
        attron(COLOR_PAIR(C_GREEN));
        printw(" [BLEED %d x%d]", enemy.dotDmg, enemy.dotTurns);
        attroff(COLOR_PAIR(C_GREEN));
    }
    if (phase2) {
        attron(COLOR_PAIR(C_PURPLE) | A_BOLD);
        printw(" [FASE 2]");
        attroff(COLOR_PAIR(C_PURPLE) | A_BOLD);
    }
    if (enemy.shield > 0) {
        attron(COLOR_PAIR(C_CYAN) | A_BOLD);
        printw(" [ARMOR %d]", enemy.shield);
        attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
    }
    if (enemyStunned) {
        attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
        printw(" [STUN]");
        attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
    }
    hpBar(4, 4, enemy.hp, enemy.maxHp, 30);

    attron(COLOR_PAIR(C_PURPLE) | A_BOLD);
    mvprintw(2, 64, "URUTAN GILIRAN");
    attroff(COLOR_PAIR(C_PURPLE) | A_BOLD);
    for (size_t i = 0; i < party.size(); i++) {
        bool cur = (curTurn == (int)i);
        move(3 + i, 64);
        if (!party[i].alive()) attron(A_DIM);
        if (cur) attron(COLOR_PAIR(C_CYAN) | A_REVERSE | A_BOLD);
        printw("%s%d.%-11s", cur ? ">" : " ", (int)i + 1, party[i].name.c_str());
        attroff(COLOR_PAIR(C_CYAN) | A_REVERSE | A_BOLD | A_DIM);
    }
    {
        bool cur = (curTurn == 4);
        int col = (enemy.dying() || phase2) ? C_PURPLE : C_RED;
        move(7, 64);
        attron(COLOR_PAIR(col) | (cur ? A_REVERSE | A_BOLD : 0));
        printw("%s5.%-11s", cur ? ">" : " ", enemy.name.c_str());
        attroff(COLOR_PAIR(col) | A_REVERSE | A_BOLD);
    }

    attron(COLOR_PAIR(C_GREEN) | A_BOLD);
    mvprintw(6, 2, "PARTY  ");
    attroff(COLOR_PAIR(C_GREEN) | A_BOLD);
    attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    printw("(SP: %d/5)", skillPoints);
    attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
    for (size_t i = 0; i < party.size(); i++) {
        const Unit& u = party[i];
        int y = 7 + i;
        drawName(u, y, 2, false, (int)i == active);
        hpBar(y, 20, u.hp, u.maxHp, 12);
        attron(COLOR_PAIR(u.ultReady() ? C_YELLOW : C_BLUE) | A_BOLD);
        printw(" EN %3d/%d", u.energy, u.maxEnergy);
        attrset(A_NORMAL);
        if (u.shield > 0) {
            attron(COLOR_PAIR(C_CYAN) | A_BOLD);
            printw(" SH%d", u.shield);
            attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
        }
        if (!u.alive()) {
            attron(COLOR_PAIR(C_RED) | A_BOLD);
            printw(" KO");
            attroff(COLOR_PAIR(C_RED) | A_BOLD);
        }
    }

    attron(COLOR_PAIR(C_BLUE) | A_BOLD);
    mvprintw(12, 2, "-------- LOG --------");
    attroff(COLOR_PAIR(C_BLUE) | A_BOLD);
    for (size_t i = 0; i < logLines.size(); i++) {
        int col = logColor(logLines[i]);
        bool newest = (i + 1 == logLines.size());
        attron(COLOR_PAIR(col) | (newest ? A_BOLD : A_DIM));
        mvprintw(13 + i, 2, "%s", logLines[i].c_str());
        attroff(COLOR_PAIR(col) | A_BOLD | A_DIM);
    }

    attron(COLOR_PAIR(C_BLUE) | A_BOLD);
    mvprintw(18, 2, "---------------------");
    attroff(COLOR_PAIR(C_BLUE) | A_BOLD);
    menuLine(19, menuText1, C_GREEN, true);
    menuLine(20, menuText2, C_CYAN, true);
    bool ready = menuText3.find("<READY>") != string::npos;
    menuLine(21, menuText3, ready ? C_YELLOW : C_WHITE, ready);
    refresh();
}

void waitMs(int ms) { usleep(ms * 1000); }

void addEnergy(Unit& u, int e) {
    u.energy += e;
    if (u.energy > u.maxEnergy) u.energy = u.maxEnergy;
}

int hitAlly(int i, int dmg) {
    Unit& u = party[i];
    int absorbed = min(u.shield, dmg);
    u.shield -= absorbed;
    int real = dmg - absorbed;
    u.hp -= real;
    if (u.hp < 0) u.hp = 0;
    if (u.alive()) addEnergy(u, 10);
    return real;
}

void hitEnemy(int dmg, bool pierce = false) {
    if (!pierce && enemy.shield > 0) {
        int absorbed = min(enemy.shield, dmg);
        enemy.shield -= absorbed;
        dmg -= absorbed;
        if (enemy.shield == 0) {
            enemyStunned = true;
            addLog("ARMOR " + eLabel + " HANCUR! Musuh terhuyung, giliran dilewati!");
        }
    }
    enemy.hp -= dmg;
    if (enemy.hp < 0) enemy.hp = 0;
}

void healAlly(int i, int amount) {
    Unit& u = party[i];
    if (!u.alive()) return;
    u.hp += amount;
    if (u.hp > u.maxHp) u.hp = u.maxHp;
}

bool partyWiped() {
    for (auto& u : party)
        if (u.alive()) return false;
    return true;
}

int chooseAlly(int active, const string& prompt) {
    drawScreen(active, prompt, "Tekan 1-4 untuk memilih, 0 untuk batal.");
    while (true) {
        int c = getch();
        if (c == '0') return -1;
        if (c >= '1' && c <= '4') {
            int t = c - '1';
            if (party[t].alive()) return t;
        }
    }
}

struct SkillInfo { string basic, skill, ult; };
SkillInfo skillInfo(int i) {
    switch (i) {
        case 0: return {"Farewell Hit (dmg kecil, +1 SP)", "Rip Home Run (dmg besar, -1 SP)", "Stardust Ace (dmg sangat besar)"};
        case 1: return {"Frigid Cudgel (dmg kecil, +1 SP)", "Ice Shield (shield 1 ally, -1 SP)", "Glacial Cascade (dmg + shield semua)"};
        case 2: return {"Thrust (dmg kecil, +1 SP)", "Cloudlance (dmg + Bleed 3 ronde, -1 SP)", "Ethereal Dream (dmg + Bleed kuat 4 ronde)"};
        default: return {"Frost Spark (dmg kecil, +1 SP)", "Heal (pulihkan 1 ally, -1 SP)", "Phoenix Rebirth (heal semua + revive + dmg)"};
    }
}

bool doAction(int i, int choice) {
    Unit& me = party[i];
    string& n = me.name;

    if (choice == '1') {
        int dmg = 0;
        switch (i) {
            case 0: dmg = rnd(35, 45); addLog(n + " memakai Farewell Hit! -" + to_string(dmg)); break;
            case 1: dmg = rnd(22, 30); addLog(n + " memakai Frigid Cudgel! -" + to_string(dmg)); break;
            case 2: dmg = rnd(30, 40); addLog(n + " memakai Thrust! -" + to_string(dmg)); break;
            default: dmg = rnd(22, 30); addLog(n + " memakai Frost Spark! -" + to_string(dmg)); break;
        }
        hitEnemy(dmg);
        addEnergy(me, 20);
        if (skillPoints < 5) skillPoints++;
        return true;
    }

    if (choice == '2') {
        if (skillPoints <= 0) {
            addLog("Skill Point tidak cukup!");
            return false;
        }
        if (i == 0) {
            int dmg = rnd(85, 105);
            hitEnemy(dmg);
            addLog(n + " memakai Rip Home Run! -" + to_string(dmg));
        } else if (i == 1) {
            int t = chooseAlly(i, "March 7th: pilih ally yang diberi Ice Shield");
            if (t < 0) return false;
            party[t].shield += 60;
            addLog(n + " memberi Ice Shield +60 ke " + party[t].name + "!");
        } else if (i == 2) {
            int dmg = rnd(50, 60);
            hitEnemy(dmg);
            enemy.dotDmg = 20;
            enemy.dotTurns = 3;
            addLog(n + " memakai Cloudlance! -" + to_string(dmg) + " + Bleed");
        } else {
            int t = chooseAlly(i, "Himeko: pilih ally yang disembuhkan");
            if (t < 0) return false;
            int h = rnd(90, 110);
            healAlly(t, h);
            addLog(n + " menyembuhkan " + party[t].name + " +" + to_string(h) + " HP!");
        }
        skillPoints--;
        addEnergy(me, 30);
        return true;
    }

    if (choice == '3') {
        if (!me.ultReady()) {
            addLog("Energi belum penuh!");
            return false;
        }
        if (i == 0) {
            int dmg = rnd(220, 280);
            hitEnemy(dmg);
            addLog(n + " ULTIMATE Stardust Ace! -" + to_string(dmg));
        } else if (i == 1) {
            int dmg = rnd(90, 120);
            hitEnemy(dmg);
            for (size_t k = 0; k < party.size(); k++)
                if (party[k].alive()) party[k].shield += 50;
            addLog(n + " ULTIMATE Glacial Cascade! -" + to_string(dmg) + ", semua +50 shield");
        } else if (i == 2) {
            int dmg = rnd(170, 210);
            hitEnemy(dmg);
            enemy.dotDmg = 40;
            enemy.dotTurns = 4;
            addLog(n + " ULTIMATE Ethereal Dream! -" + to_string(dmg) + " + Bleed kuat");
        } else {
            int dmg = rnd(110, 150);
            hitEnemy(dmg);
            for (size_t k = 0; k < party.size(); k++) {
                if (!party[k].alive()) {
                    party[k].hp = party[k].maxHp * 25 / 100;
                } else {
                    healAlly(k, 100);
                }
            }
            addLog(n + " ULTIMATE Phoenix Rebirth! heal+revive, musuh -" + to_string(dmg));
        }
        me.energy = 0;
        return true;
    }

    return false;
}

void playerTurn(int i) {
    curTurn = i;
    turnText = party[i].name + " (" + party[i].role + ")";
    SkillInfo si = skillInfo(i);

    while (true) {
        drawScreen(i, "1. " + si.basic, "2. " + si.skill,
                   "3. " + si.ult + (party[i].ultReady() ? "  <READY>" : ""));
        int c = getch();
        if (c != '1' && c != '2' && c != '3') continue;
        if (doAction(i, c)) break;
    }
    drawScreen(i);
    waitMs(900);
}

void phaseTransition() {
    phase2 = true;
    curTurn = 4;
    turnText = enemy.name + " (GILIRAN DISELA!)";
    addLog("!!! " + eLabel + " MENGAMUK - FASE 2 dimulai !!!");
    flash();
    drawScreen(-1);
    waitMs(1300);

    for (size_t k = 0; k < party.size(); k++)
        if (party[k].alive()) hitAlly(k, (int)(rnd(35, 50) * diffDmgMul[difficulty]));

    if (enemyType == 0) {
        addLog("Voidranger langsung beraksi: VOID ROAR! Semua ally terkena damage.");
    } else {
        enemy.shield += 200;
        addLog("Irontomb langsung beraksi: GRAVE QUAKE! Semua terkena damage, armor +200.");
    }
    drawScreen(-1);
    waitMs(1400);
}

void voidrangerAttack(int target, int atk, double m) {
    auto D = [&](int a, int b) { return (int)(rnd(a, b) * m); };
    int type;
    if (!phase2) type = atk <= 35 ? 0 : atk <= 60 ? 1 : atk <= 80 ? 2 : 3;
    else         type = atk <= 20 ? 0 : atk <= 40 ? 1 : atk <= 65 ? 2 : atk <= 80 ? 3 : 4;

    const string& tn = party[target].name;
    if (type == 0) {
        int r = hitAlly(target, D(30, 45));
        addLog("Voidranger: SLASH ke " + tn + "! -" + to_string(r));
    } else if (type == 1) {
        int r = hitAlly(target, D(65, 85));
        addLog("Voidranger: VOID STRIKE (berat) ke " + tn + "! -" + to_string(r));
    } else if (type == 2) {
        for (size_t k = 0; k < party.size(); k++)
            if (party[k].alive()) hitAlly(k, D(18, 28));
        addLog("Voidranger: DARK WAVE! Semua ally terkena damage.");
    } else if (type == 3) {
        int r = hitAlly(target, D(25, 35));
        int heal = phase2 ? 60 : 40;
        enemy.hp = min(enemy.maxHp, enemy.hp + heal);
        addLog("Voidranger: LIFE DRAIN ke " + tn + "! -" + to_string(r) + ", musuh +" + to_string(heal) + " HP");
    } else {
        int r = hitAlly(target, D(75, 95));
        addLog("Voidranger: ANNIHILATION BEAM (fase 2) ke " + tn + "! -" + to_string(r));
    }
}

void irontombAttack(int target, int atk, double m) {
    auto D = [&](int a, int b) { return (int)(rnd(a, b) * m); };
    int type;
    if (!phase2) type = atk <= 30 ? 0 : atk <= 60 ? 1 : atk <= 80 ? 2 : 3;
    else         type = atk <= 25 ? 0 : atk <= 50 ? 1 : atk <= 65 ? 2 : atk <= 80 ? 3 : 4;
    if (type == 3 && enemy.shield >= 300) type = 0;

    Unit& t = party[target];
    if (type == 0) {
        int r = hitAlly(target, D(60, 80));
        addLog("Irontomb: IRON SMASH ke " + t.name + "! -" + to_string(r));
    } else if (type == 1) {
        for (size_t k = 0; k < party.size(); k++)
            if (party[k].alive()) hitAlly(k, D(18, 28));
        addLog("Irontomb: TOMB SLAM! Semua ally terkena damage.");
    } else if (type == 2) {
        t.shield = 0;
        t.energy = max(0, t.energy - 30);
        int r = hitAlly(target, D(20, 30));
        addLog("Irontomb: RUST CURSE ke " + t.name + "! shield hancur, energi -30, -" + to_string(r));
    } else if (type == 3) {
        enemy.shield += 150;
        addLog("Irontomb: FORTIFY! Armor +150 (total " + to_string(enemy.shield) + ")");
    } else {
        t.shield = 0;
        int r = hitAlly(target, D(60, 80));
        addLog("Irontomb: COFFIN CRUSH (fase 2) ke " + t.name + "! shield hancur, -" + to_string(r));
    }
}

void enemyAttack() {
    vector<int> alive;
    for (size_t k = 0; k < party.size(); k++)
        if (party[k].alive()) alive.push_back(k);
    if (alive.empty()) return;
    int target = alive[rand() % alive.size()];

    double m = (phase2 ? 1.4 : 1.0) * diffDmgMul[difficulty];
    int atk = rnd(1, 100);
    if (enemyType == 0) voidrangerAttack(target, atk, m);
    else                irontombAttack(target, atk, m);
}

void enemyTurn() {
    curTurn = 4;
    turnText = enemy.name + " (Musuh)";
    drawScreen(-1);
    waitMs(500);

    if (enemy.dotTurns > 0) {
        hitEnemy(enemy.dotDmg, true);
        enemy.dotTurns--;
        addLog(eLabel + " terkena Bleed! -" + to_string(enemy.dotDmg));
        drawScreen(-1);
        waitMs(800);
        if (!enemy.alive()) return;
        if (!phase2 && enemy.dying()) {
            phase2 = true;
            addLog("!!! " + eLabel + " MENGAMUK - FASE 2 dimulai !!!");
            flash();
            drawScreen(-1);
            waitMs(1200);
        }
    }

    if (enemyStunned) {
        enemyStunned = false;
        addLog(eLabel + " terhuyung! Giliran dilewati.");
        drawScreen(-1);
        waitMs(1200);
        return;
    }

    enemyAttack();
    drawScreen(-1);
    waitMs(1100);
}

void setupEnemy(int type) {
    if (type == 0) {
        int hp = (int)(1500 * diffHpMul[difficulty]);
        enemy = {"VOIDRANGER", "Boss", hp, hp, 0, 0, 0, 0, 0};
        eLabel = "Voidranger";
    } else {
        int hp = (int)(1800 * diffHpMul[difficulty]);
        enemy = {"IRONTOMB", "Boss", hp, hp, 0, 0, 250, 0, 0};
        eLabel = "Irontomb";
    }
}

void initBattle() {
    party.clear();
    party.push_back({"Trailblazer", "Fighter", 180, 180, 0, 100, 0, 0, 0});
    party.push_back({"March 7th", "Shielder", 160, 160, 0, 90, 0, 0, 0});
    party.push_back({"Dan Heng", "Damager", 130, 130, 0, 100, 0, 0, 0});
    party.push_back({"Himeko", "Healer", 120, 120, 0, 120, 0, 0, 0});
    setupEnemy(enemyType);
    skillPoints = diffStartSP[difficulty];
    roundNo = 1;
    phase2 = false;
    enemyStunned = false;
    curTurn = 0;
    logLines.clear();
    addLog("Pertarungan dimulai! Kalahkan " + eLabel + "! [" + diffName[difficulty] + "]");
}

bool battle() {
    initBattle();

    while (true) {
        for (size_t i = 0; i < party.size(); i++) {
            if (!party[i].alive()) continue;
            playerTurn(i);
            if (!enemy.alive()) return true;
            if (!phase2 && enemy.dying()) {
                phaseTransition();
                if (partyWiped()) return false;
            }
        }
        enemyTurn();
        if (!enemy.alive()) return true;
        if (partyWiped()) return false;
        roundNo++;
    }
}

int calcScore(bool win) {
    const double mul[3] = {0.5, 1.0, 1.5};
    double s;
    if (win) {
        int totalHp = 0, alive = 0;
        for (auto& u : party)
            if (u.alive()) { totalHp += u.hp; alive++; }
        s = 5000 + max(0, 30 - roundNo) * 100 + alive * 500 + totalHp * 3;
    } else {
        s = (enemy.maxHp - enemy.hp) / 2;
    }
    return (int)(s * mul[difficulty]);
}

void saveScore(bool win, int score) {
    ofstream f(SCORE_FILE, ios::app);
    if (!f) return;
    time_t t = time(0);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", localtime(&t));
    f << buf << " | " << eLabel << " | " << diffName[difficulty] << " | "
      << (win ? "MENANG" : "KALAH") << " | Ronde " << roundNo
      << " | Skor " << score << "\n";
}

void scoreScreen() {
    vector<pair<int, string>> rows;
    ifstream f(SCORE_FILE);
    string line;
    while (getline(f, line)) {
        size_t p = line.rfind("Skor ");
        if (p == string::npos) continue;
        rows.push_back({atoi(line.c_str() + p + 5), line});
    }
    sort(rows.begin(), rows.end(),
         [](const pair<int, string>& a, const pair<int, string>& b) { return a.first > b.first; });

    erase();
    attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    mvprintw(1, 2, "=== PAPAN SKOR (10 TERBAIK) ===");
    attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);

    if (rows.empty()) {
        attron(COLOR_PAIR(C_WHITE));
        mvprintw(3, 2, "Belum ada skor tersimpan.");
        attroff(COLOR_PAIR(C_WHITE));
    }
    for (size_t i = 0; i < rows.size() && i < 10; i++) {
        attron(COLOR_PAIR(i == 0 ? C_YELLOW : C_WHITE) | (i == 0 ? A_BOLD : 0));
        mvprintw(3 + i, 2, "%2d. %s", (int)i + 1, rows[i].second.c_str());
        attroff(COLOR_PAIR(C_YELLOW) | COLOR_PAIR(C_WHITE) | A_BOLD);
    }
    attron(COLOR_PAIR(C_CYAN) | A_BOLD);
    mvprintw(15, 2, "Tekan tombol apa saja untuk kembali.");
    attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
    refresh();
    getch();
}

void resultScreen(bool win) {
    int score = calcScore(win);
    saveScore(win, score);

    timeout(90);
    int key = ERR;
    while (key == ERR) {
        erase();
        int h, w;
        getmaxyx(stdscr, h, w);
        drawStars();
        if (win) {
            string t = "===== V I C T O R Y ! =====";
            drawRainbowText(10, (w - (int)t.size()) / 2, t);
            attron(COLOR_PAIR(C_WHITE) | A_BOLD);
            mvprintw(12, 20, "%s dikalahkan dalam %d ronde (%s).", eLabel.c_str(), roundNo, diffName[difficulty]);
            attroff(COLOR_PAIR(C_WHITE) | A_BOLD);
            attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
            mvprintw(13, 20, "SKOR: %d  (tersimpan di %s)", score, SCORE_FILE);
            attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
        } else {
            attron(COLOR_PAIR(C_RED) | ((animFrame / 3) % 2 ? A_BOLD : A_DIM));
            mvprintw(10, 28, "===== D E F E A T ! =====");
            attroff(COLOR_PAIR(C_RED) | A_BOLD | A_DIM);
            attron(COLOR_PAIR(C_PURPLE));
            mvprintw(12, 24, "Seluruh party telah gugur...");
            attroff(COLOR_PAIR(C_PURPLE));
            attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
            mvprintw(13, 24, "SKOR: %d  (tersimpan di %s)", score, SCORE_FILE);
            attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
        }
        if ((animFrame / 5) % 2 == 0) {
            attron(COLOR_PAIR(C_CYAN) | A_BOLD);
            mvprintw(15, 24, "Tekan tombol apa saja...");
            attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
        }
        refresh();
        animFrame++;
        key = getch();
    }
    timeout(-1);
}

void howToPlay() {
    erase();
    attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
    mvprintw(1, 2, "=== CARA BERMAIN ===");
    attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);

    attron(COLOR_PAIR(C_WHITE));
    mvprintw(3, 2, "- Pertarungan bergiliran: tiap karakter bergerak, lalu musuh.");
    mvprintw(4, 2, "- 1 = Basic (+1 Skill Point), 2 = Skill (-1 SP), 3 = Ultimate.");
    mvprintw(5, 2, "- Ultimate butuh energi penuh (aura kuning <{ }> di nama).");
    mvprintw(6, 2, "- Nama MERAH = karakter sekarat, UNGU = musuh sekarat (HP < 30%%).");
    attroff(COLOR_PAIR(C_WHITE));

    attron(COLOR_PAIR(C_GREEN) | A_BOLD);
    mvprintw(8, 2, "KARAKTER:");
    attroff(COLOR_PAIR(C_GREEN) | A_BOLD);
    attron(COLOR_PAIR(C_CYAN));
    mvprintw(9, 2, "  Trailblazer: Fighter | March 7th: Shielder | Dan Heng: Bleed | Himeko: Healer");
    attroff(COLOR_PAIR(C_CYAN));

    attron(COLOR_PAIR(C_RED) | A_BOLD);
    mvprintw(11, 2, "MUSUH:");
    attroff(COLOR_PAIR(C_RED) | A_BOLD);
    attron(COLOR_PAIR(C_WHITE));
    mvprintw(12, 2, "  VOIDRANGER: Slash, Void Strike, Dark Wave, Life Drain.");
    mvprintw(13, 2, "  IRONTOMB  : punya ARMOR. Hancurkan armor -> musuh STUN 1 giliran.");
    mvprintw(14, 2, "              Serangan: Iron Smash, Tomb Slam, Rust Curse, Fortify.");
    mvprintw(15, 2, "              Bleed menembus armor.");
    attroff(COLOR_PAIR(C_WHITE));

    attron(COLOR_PAIR(C_PURPLE) | A_BOLD);
    mvprintw(17, 2, "FASE BOSS: HP musuh < 30%% -> musuh langsung menyela giliran,");
    mvprintw(18, 2, "damage +40%% dan serangan baru (Annihilation Beam / Coffin Crush).");
    attroff(COLOR_PAIR(C_PURPLE) | A_BOLD);

    attron(COLOR_PAIR(C_YELLOW));
    mvprintw(20, 2, "Tingkat kesulitan mengubah HP musuh, damage musuh, dan SP awal.");
    attroff(COLOR_PAIR(C_YELLOW));

    attron(COLOR_PAIR(C_CYAN) | A_BOLD);
    mvprintw(22, 2, "Tekan tombol apa saja untuk kembali.");
    attroff(COLOR_PAIR(C_CYAN) | A_BOLD);
    refresh();
    getch();
}

void drawMenuItem(int y, int x, int index, const string& label, bool selected) {
    char buf[64];
    snprintf(buf, sizeof(buf), " %d. %-22s ", index + 1, label.c_str());
    if (selected) {
        int col = rainbow[(animFrame / 3) % 6];
        attron(COLOR_PAIR(col) | A_REVERSE | A_BOLD);
        mvprintw(y, x, "%s", buf);
        attroff(COLOR_PAIR(col) | A_REVERSE | A_BOLD);
        const char* arrows[4] = {">  ", ">> ", ">>>", ">> "};
        const char* arrowsL[4] = {"  <", " <<", "<<<", " <<"};
        int a = (animFrame / 2) % 4;
        attron(COLOR_PAIR(C_YELLOW) | A_BOLD);
        mvprintw(y, x - 4, "%s", arrows[a]);
        mvprintw(y, x + (int)strlen(buf) + 1, "%s", arrowsL[a]);
        attroff(COLOR_PAIR(C_YELLOW) | A_BOLD);
    } else {
        attron(COLOR_PAIR(C_WHITE));
        mvprintw(y, x, "%s", buf);
        attroff(COLOR_PAIR(C_WHITE));
    }
}

int listMenu(const string& title, const vector<string>& items, const vector<string>& desc, int sel) {
    int n = items.size();
    timeout(80);
    while (true) {
        int h, w;
        getmaxyx(stdscr, h, w);
        erase();
        drawStars();
        drawRainbowText(3, 10, title);
        drawSparkleLine(4, 10, (int)title.size());
        for (int i = 0; i < n; i++) drawMenuItem(6 + i * 2, 16, i, items[i], i == sel);

        attron(COLOR_PAIR(C_CYAN) | A_BOLD);
        mvprintw(7 + n * 2, 10, "%s", desc[sel].c_str());
        attroff(COLOR_PAIR(C_CYAN) | A_BOLD);

        attron(COLOR_PAIR(C_BLUE) | A_BOLD);
        mvprintw(18, 10, "Panah + Enter atau tekan angka. 0 = kembali");
        attroff(COLOR_PAIR(C_BLUE) | A_BOLD);
        drawTrain();
        refresh();
        animFrame++;

        int c = getch();
        if (c == ERR) continue;
        if (c == KEY_UP) sel = (sel + n - 1) % n;
        else if (c == KEY_DOWN) sel = (sel + 1) % n;
        else if (c == '\n' || c == KEY_ENTER) return sel;
        else if (c == '0' || c == 'q' || c == 27) return -1;
        else if (c >= '1' && c < '1' + n) return c - '1';
    }
}

int chooseEnemyMenu() {
    return listMenu("PILIH MUSUH",
                    {"Voidranger", "Irontomb"},
                    {"HP 1500 | Fase 2 saat HP < 30%: Void Roar, damage +40%, Annihilation Beam",
                     "HP 1800 + Armor 250 | Hancurkan armor = STUN. Fase 2: Grave Quake, Coffin Crush"},
                    enemyType);
}

void difficultyMenu() {
    int d = listMenu("TINGKAT KESULITAN",
                     {"Mudah", "Normal", "Sulit"},
                     {"HP musuh x0.7 | damage musuh x0.7 | mulai dengan 5 Skill Point",
                      "HP musuh x1.0 | damage musuh x1.0 | mulai dengan 3 Skill Point",
                      "HP musuh x1.35 | damage musuh x1.3 | mulai dengan 2 Skill Point"},
                     difficulty);
    if (d >= 0) difficulty = d;
}

int mainMenu() {
    const int N = 5;
    int sel = 0;
    timeout(80);
    while (true) {
        string items[N] = {"Mulai Game", string("Kesulitan: ") + diffName[difficulty],
                           "Cara Bermain", "Papan Skor", "Keluar"};
        int h, w;
        getmaxyx(stdscr, h, w);
        erase();
        drawStars();
        drawBanner(w);

        for (int i = 0; i < N; i++) drawMenuItem(9 + i * 2, w / 2 - 14, i, items[i], i == sel);

        attron(COLOR_PAIR(C_BLUE) | A_BOLD);
        mvprintw(19, 22, "Panah atas/bawah + Enter, atau tekan 1-5");
        attroff(COLOR_PAIR(C_BLUE) | A_BOLD);
        drawTrain();
        refresh();
        animFrame++;

        int c = getch();
        if (c == ERR) continue;
        if (c == KEY_UP) sel = (sel + N - 1) % N;
        else if (c == KEY_DOWN) sel = (sel + 1) % N;
        else if (c == '\n' || c == KEY_ENTER) return sel;
        else if (c >= '1' && c <= '5') return c - '1';
    }
}

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    if (has_colors()) initColors();
    srand(time(0));

    bool running = true;
    while (running) {
        int m = mainMenu();
        if (m == 0) {
            int e = chooseEnemyMenu();
            timeout(-1);
            if (e >= 0) {
                enemyType = e;
                bool win = battle();
                resultScreen(win);
            }
        } else if (m == 1) {
            difficultyMenu();
        } else if (m == 2) {
            timeout(-1);
            howToPlay();
        } else if (m == 3) {
            timeout(-1);
            scoreScreen();
        } else {
            running = false;
        }
    }

    endwin();
    return 0;
}
