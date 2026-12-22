/*

# Conway's Game of Life

1. Underpopulation:  A live cell with < 2 live neighbors -> dies
2. Survival: A live cell with 2-3 live neighbors -> lives
3. Overpopulation: A live cell with > 3 live neighbors -> dies
4. Reproduction: A dead cell with = 3 live neighbors -> lives



Cell:
    next_state: next state the cell will be in: 0=dead, 1=live
    x: x-offset from universe origin
    y: y-offset from universe origin
    
Universe:
    ncells: number of live cells
    live: list of cells
    dead: additional "dead" cells
    
    - Procedure to sort an arbitrary range of cells
        - Sorts by (next_state, y, x)
        - Sort by y makes iterative display of state easier (maybe?)
    - Procedure to lookup state of a cell by (x,y), optional activation
        - Binary search of "live" list in y, then x
        - Default = dead
        - If not in list and activation needed, then sorted append after "live" list
            

- Start of game:  first N cells are marked "live" and given (x,y) coordinates
    - Sort if necessary
- Generation:
    - Loop over all N live cells w/ activation on lookup
        - Sum of states for:
            - (x, y-1)
            - (x, y+1)
            - (x-1, y-1)
            - (x-1, y)
            - (x-1, y+1)
            - (x+1, y-1)
            - (x+1, y)
            - (x+1, y+1)
    - Move end of "live" list forward, past activated cells
        - Loop over remaining activated cells, w/o activation on lookup
    - Sort "live" + activated range
    - Move end of "live" list back, just after last "live" cell (discard dead activations)

*/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <ncurses.h>

//

#ifndef LIFE_UNIVERSE_DELTA_SIZE
#define LIFE_UNIVERSE_DELTA_SIZE  100
#endif

//

#ifndef LIFE_NO_LOGGING
static int logmsg(bool is_fatal, const char* fmt, ...)
{
    static FILE     *logfptr = NULL;
    va_list         argv;
    int             rc;
    
    if ( logfptr == NULL ) {
        logfptr = fopen("life.log", "w");
        setvbuf(logfptr, NULL, _IONBF, 0);
    }
    va_start(argv, fmt);
    rc = vfprintf(logfptr, fmt, argv);
    va_end(argv);
    if ( is_fatal ) {
        endwin();
        exit(0);
    }
    return rc;
}
#else
#   define logmsg(F, FMT, ...)
#endif

//

enum {
    kcell_state_dead = 0,       /*!< cell is dead */
    kcell_state_live = 1        /*!< cell is live */
};

//

typedef struct {
    unsigned int    state;          /*!< state of this cell */
    unsigned int    next_state;     /*!< next state of this cell */
    int             y, x;           /*!< location of cell */
} cell_t;

//

int
cell_cmp_full(
    const void  *arg1,
    const void  *arg2
)
{
    /* Return -1 if arg1 < arg2; +1 if arg1 > arg2; 0 if arg1 == arg2 */
    cell_t      *CELL1 = (cell_t*)arg1,
                *CELL2 = (cell_t*)arg2;
                
    if ( CELL1->state != CELL2->state ) {
        /* If CELL1 is live and CELL2 is not, the order is ascending */
        return CELL1->state ? -1 : +1;
    }
    
    if ( CELL1->y < CELL2->y ) return -1;
    if ( CELL1->y > CELL2->y ) return +1;
    if ( CELL1->x < CELL2->x ) return -1;
    if ( CELL1->x > CELL2->x ) return +1;
    return 0;
}

//

int
cell_cmp_coord(
    const void  *arg1,
    const void  *arg2
)
{
    /* Return -1 if arg1 < arg2; +1 if arg1 > arg2; 0 if arg1 == arg2 */
    cell_t      *CELL1 = (cell_t*)arg1,
                *CELL2 = (cell_t*)arg2;
    
    if ( CELL1->y < CELL2->y ) return -1;
    if ( CELL1->y > CELL2->y ) return +1;
    if ( CELL1->x < CELL2->x ) return -1;
    if ( CELL1->x > CELL2->x ) return +1;
    return 0;
}

//
////
//

typedef struct {
    unsigned int    ncells;         /*!< number of cells in array */
    unsigned int    nlive;          /*!< number of live cells in array */
    unsigned int    npopmax;        /*!< maximum number of live cells observed */
    unsigned int    generation;     /*!< current generation number */
    cell_t          *unused_ptr;    /*!< pointer to next allocatable cell in cells array */
    cell_t          *activated_ptr; /*!< pointer to start of cells activated in this generation */
    cell_t          *end_ptr;       /*!< pointer just past allocated cells array */
    cell_t          cells[];
} universe_t;

//

universe_t*
universe_alloc(void)
{
    universe_t  *new_unvrs = (universe_t*)malloc(sizeof(universe_t) + 
                                        LIFE_UNIVERSE_DELTA_SIZE * sizeof(cell_t));
    if ( new_unvrs ) {
        new_unvrs->ncells = LIFE_UNIVERSE_DELTA_SIZE;
        new_unvrs->nlive = 0;
        new_unvrs->npopmax = 0;
        new_unvrs->generation = 0;
        new_unvrs->activated_ptr = new_unvrs->unused_ptr = new_unvrs->cells;
        new_unvrs->end_ptr = new_unvrs->cells + LIFE_UNIVERSE_DELTA_SIZE;
    }
    return new_unvrs;
}

//

void
universe_dealloc(
    universe_t  *unvrs
)
{
    free((void*)unvrs);
}

//

void
universe_summary(
    universe_t  *unvrs
)
{
    cell_t      *cells = unvrs->cells;
    int         x_min = INT_MAX, x_max = INT_MIN,
                y_min = INT_MAX, y_max = INT_MIN;
    
    while ( cells < unvrs->unused_ptr ) {
        if ( cells->x < x_min ) x_min = cells->x;
        if ( cells->x > x_max ) x_max = cells->x;
        if ( cells->y < y_min ) y_min = cells->y;
        if ( cells->y > y_max ) y_max = cells->y;
        cells++;
    }
    cells = unvrs->cells;
    
    fprintf(stderr, "UNIVERSE@%p [ncells=%u, nlive=%u, npopmax=%u, gen=%u, x=(%d,%d), y=(%d,%d)] {\n",
            unvrs, unvrs->ncells, unvrs->nlive, unvrs->npopmax, unvrs->generation,
            x_min, x_max, y_min, y_max);
    while ( cells < unvrs->unused_ptr ) {
        fprintf(stderr, "    { state=%u > %u, y=%d, x=%d }\n",
                cells->state, cells->next_state, cells->y, cells->x);
        cells++;
    }
    fprintf(stderr, "}\n");
}

//

void
universe_grow(
    universe_t* *unvrs
)
{
    unsigned int    ncells = (*unvrs)->ncells + LIFE_UNIVERSE_DELTA_SIZE;
    universe_t      *new_unvrs;
    cell_t          *old_cells = (*unvrs)->cells;
    
    new_unvrs = (universe_t*)realloc(*unvrs, sizeof(universe_t) +
                        ncells * sizeof(cell_t));
    if ( ! new_unvrs ) {
        fprintf(stderr, "FATAL:  unable to expand the universe\n");
        exit(ENOMEM);
    }
    new_unvrs->ncells = ncells;
    new_unvrs->unused_ptr = new_unvrs->cells + (new_unvrs->unused_ptr - old_cells);
    new_unvrs->activated_ptr = new_unvrs->cells + (new_unvrs->activated_ptr - old_cells);
    new_unvrs->end_ptr = new_unvrs->cells + ncells;
    *unvrs = new_unvrs;
}

//

void
universe_sort_live(
    universe_t  *unvrs
)
{
    /* Sort all cells between the start of the array and
     * the activated pointer */
    unsigned int    ncells = unvrs->activated_ptr - unvrs->cells,
                    i = 0;

#ifndef LIFE_USE_SELECTION_QSORT
    /* Selection sort: */
    while ( i < ncells ) {
        unsigned int    i_min = i, j = i;
        
        while ( j < ncells ) {
            if ( cell_cmp_full(&unvrs->cells[j], &unvrs->cells[i_min]) < 0 ) i_min = j;
            j++;
        }
        if ( i_min != i ) {
            cell_t  tmp_cell = unvrs->cells[i];
            unvrs->cells[i] = unvrs->cells[i_min];
            unvrs->cells[i_min] = tmp_cell;
        }
        i++;
    }
#else
    qsort(unvrs->cells, ncells, sizeof(cell_t), cell_cmp_full);
#endif
}

//

void
universe_sort_liveact(
    universe_t  *unvrs
)
{
    /* Sort all cells between the start of the array and
     * the unused pointer */
    unsigned int    ncells = unvrs->unused_ptr - unvrs->cells,
                    i = 0;
#ifndef LIFE_USE_SELECTION_QSORT
    /* Selection sort: */
    while ( i < ncells ) {
        unsigned int    i_min = i, j = i;
        
        while ( j < ncells ) {
            if ( cell_cmp_full(&unvrs->cells[j], &unvrs->cells[i_min]) < 0 ) i_min = j;
            j++;
        }
        if ( i_min != i ) {
            cell_t  tmp_cell = unvrs->cells[i];
            unvrs->cells[i] = unvrs->cells[i_min];
            unvrs->cells[i_min] = tmp_cell;
        }
        i++;
    }
#else
    qsort(unvrs->cells, ncells, sizeof(cell_t), cell_cmp_full);
#endif
}

//

unsigned int
universe_state(
    universe_t* *unvrs,
    int         y,
    int         x,
    bool        should_activate
)
{
    unsigned int    state = kcell_state_dead;
    cell_t          srch_cell = { .y = y, .x = x }, *found_cell;
    

    /* First search the live range: */
    found_cell = bsearch(&srch_cell, (*unvrs)->cells,
                            (*unvrs)->activated_ptr - (*unvrs)->cells,
                            sizeof(cell_t), cell_cmp_coord);
    /* Try the activation range if not found: */
    if ( ! found_cell && ((*unvrs)->unused_ptr != (*unvrs)->activated_ptr) ) {
        found_cell = bsearch(&srch_cell, (*unvrs)->activated_ptr,
                                (*unvrs)->unused_ptr - (*unvrs)->activated_ptr,
                                sizeof(cell_t), cell_cmp_coord);
    }
    if ( found_cell ) {
        state = found_cell->state;
    } else if ( should_activate ) {
        cell_t  *insert_at;
        
        if ( (*unvrs)->unused_ptr == (*unvrs)->end_ptr ) universe_grow(unvrs);
        
        /* Sorted insertion: */
        insert_at = (*unvrs)->activated_ptr;
        while ( insert_at < (*unvrs)->unused_ptr ) {
            int     cmp = cell_cmp_coord(&srch_cell, insert_at);
            
            if ( cmp < 0 ) {
                memmove(insert_at + 1, insert_at, sizeof(cell_t) * ((*unvrs)->unused_ptr - insert_at));
                break;
            }
            else if ( cmp == 0 ) {
                logmsg(true, "ERROR:  activation insert found duplicate cell: (%d,%d)\n",
                        insert_at->x, insert_at->y);
            }
            insert_at++;
        }
        insert_at->state = insert_at->next_state = kcell_state_dead;
        insert_at->y = y;
        insert_at->x = x;
        (*unvrs)->unused_ptr++;
    }
    return state;
}

//

void
universe_cpr(
    universe_t* *unvrs,
    int         y,
    int         x
)
{
    if ( (*unvrs)->unused_ptr == (*unvrs)->end_ptr ) universe_grow(unvrs);
    (*unvrs)->unused_ptr->state = kcell_state_live;
    (*unvrs)->unused_ptr->y = y;
    (*unvrs)->unused_ptr->x = x;
    (*unvrs)->unused_ptr++;
    (*unvrs)->activated_ptr++;
    (*unvrs)->nlive++;
}

//

bool
universe_generation(
    universe_t* *unvrs
)
{
    universe_t      *U = *unvrs;
    cell_t          *cur_cell = U->cells;
    unsigned int    i = 0;
    
    /* Process current-generation living cells: */
    while ( cur_cell < U->activated_ptr ) {
        unsigned int    count;
        int             x = cur_cell->x, y = cur_cell->y;
        
        /* Check positional limits: */
        if ( y == INT_MIN || y == INT_MAX ) {
            logmsg(true, "ERROR:  (live) evolution has hit the 32-bit y-distance limit\n");
        }
        if ( x == INT_MIN || x == INT_MAX ) {
            logmsg(true, "ERROR:  (live) evolution has hit the 32-bit x-distance limit\n");
        }
        
        /* Sum all neighbor states: */
        count  = universe_state(unvrs, y - 1, x    , true);
        count += universe_state(unvrs, y + 1, x    , true);
        count += universe_state(unvrs, y - 1, x - 1, true);
        count += universe_state(unvrs, y    , x - 1, true);
        count += universe_state(unvrs, y + 1, x - 1, true);
        count += universe_state(unvrs, y - 1, x + 1, true);
        count += universe_state(unvrs, y,     x + 1, true);
        count += universe_state(unvrs, y + 1, x + 1, true);
        
        /* Redo cur_cell pointer in case of realloc: */
        U = *unvrs;
        cur_cell = &U->cells[i];
        
        /* Decide fate: */
        if ( count >= 2 && count <= 3 ) {
            /* Survival */
            cur_cell->next_state = kcell_state_live;
        } else {
            /* Death! */
            cur_cell->next_state = kcell_state_dead;
        }

        i++, cur_cell++;
    }
    
    /* Now process any cells introduced into the activation state: */
    while ( cur_cell < U->unused_ptr ) {
        unsigned int    count;
        int             x = cur_cell->x, y = cur_cell->y;
        
        /* Check positional limits: */
        if ( y == INT_MIN || y == INT_MAX ) {
            logmsg(true, "ERROR:  (dead) evolution has hit the 32-bit y-distance limit\n");
        }
        if ( x == INT_MIN || x == INT_MAX ) {
            logmsg(true, "ERROR:  (dead) evolution has hit the 32-bit x-distance limit\n");
        }
        
        /* Sum all neighbor states: */
        count  = universe_state(unvrs, y - 1, x    , false);
        count += universe_state(unvrs, y + 1, x    , false);
        count += universe_state(unvrs, y - 1, x - 1, false);
        count += universe_state(unvrs, y    , x - 1, false);
        count += universe_state(unvrs, y + 1, x - 1, false);
        count += universe_state(unvrs, y - 1, x + 1, false);
        count += universe_state(unvrs, y,     x + 1, false);
        count += universe_state(unvrs, y + 1, x + 1, false);
        
        /* Decide fate: */
        if ( count == 3 ) {
            /* Survival */
            cur_cell->next_state = kcell_state_live;
        } else {
            cur_cell->next_state = kcell_state_dead;
        }

        i++, cur_cell++;
    }
    
    /* Work backwards copying next state into actual state: */
    while ( cur_cell-- > U->cells ) cur_cell->state = cur_cell->next_state;
    
    /* Sort! */
    universe_sort_liveact(U);
    
    /* Move the unused pointer back to the first dead cell */
    while ( U->unused_ptr > U->cells ) {
        /* We're okay to look back one element in the array: */
        if ( (U->unused_ptr - 1)->state == kcell_state_live ) break;
        U->unused_ptr--;
    }
    U->activated_ptr = U->unused_ptr;
    
    U->nlive = (U->unused_ptr - U->cells);
    if ( U->nlive > U->npopmax ) U->npopmax = U->nlive;
    U->generation++;
    
    return true;
}

//

void
universe_print(
    universe_t  *unvrs,
    WINDOW      *unvrswndw
)
{
    cell_t      *cell = unvrs->cells;
    int         w, h, w_2, h_2;
    
    getmaxyx(unvrswndw, h, w);
    h_2 = h / 2, w_2 = w / 2;
    while ( cell < unvrs->unused_ptr ) {
        int     x = w_2 + cell->x, y = h_2 + cell->y;
        
        if ( x >= 0 && x < w && y >= 0 && y < h ) mvwaddch(unvrswndw, y, x, ' '|A_REVERSE);
        cell++;
    }
}

//

bool
universe_has_dups(
    universe_t  *unvrs
)
{
    cell_t      *cell = unvrs->cells;
    bool        result = false;
    
    while ( cell < (unvrs->unused_ptr - 1) ) {
        if ( cell->x == (cell+1)->x && cell->y == (cell+1)->y ) {
            logmsg(false, "ERROR:  duplicated cell (%d,%d)\n", cell->x, cell->y);
            result = true;
        }
        cell++;
    }
    return result;
}

//

void
universe_init(
    universe_t* *unvrs,
    int         nlines,
    const char* *lines
)
{
    int         linelen = strlen(lines[0]);
    int         x_0, y_0;
    
    x_0 = -linelen / 2, y_0 = -nlines / 2;
    while ( nlines-- ) {
        int         x = x_0, n = linelen;
        const char  *line = *lines++;
        
        while ( n-- ) {
            if ( *line++ == 'O' ) universe_cpr(unvrs, y_0, x);
            x++;
        }
        y_0++;
    }
    universe_sort_live(*unvrs);
    (*unvrs)->nlive = (*unvrs)->activated_ptr - (*unvrs)->cells;
}

//

static int          FIGURE_EIGHT_NLINES = 6;
static const char*  FIGURE_EIGHT_LINES[] = {
                        "OOO...",
                        "OOO...",
                        "OOO...",
                        "...OOO",
                        "...OOO",
                        "...OOO", };

static int          LWSS_NLINES = 4;
static const char*  LWSS_LINES[] = {
                        ".O..O",
                        "O....",
                        "O...O",
                        "OOOO.", };

static int          R_PENTOMINO_NLINES = 3;
static const char*  R_PENTOMINO_LINES[] = {
                        ".OO",
                        "OO.",
                        ".O.", };

static int          TOAD_NLINES = 2;
static const char*  TOAD_LINES[] = {
                        ".OOO",
                        "OOO.", };

static int          PULSAR_NLINES = 13;
static const char*  PULSAR_LINES[] = {
                        "..OOO...OOO..",
                        ".............",
                        "O....O.O....O",
                        "O....O.O....O",
                        "O....O.O....O",
                        "..OOO...OOO..",
                        ".............",
                        "..OOO...OOO..",
                        "O....O.O....O",
                        "O....O.O....O",
                        "O....O.O....O",
                        ".............",
                        "..OOO...OOO..", };

static int          DIEHARD_NLINES = 3;
static const char*  DIEHARD_LINES[] = {
                        "......O.",
                        "OO......",
                        ".O...OOO", };

static int          ACORN_NLINES = 3;
static const char*  ACORN_LINES[] = {
                        ".O.....",
                        "...O...",
                        "OO..OOO", };

//

int
main()
{
    universe_t  *U = universe_alloc();
    bool        is_running = true,
                does_wait = false;
    int         stride = 1;
    
    initscr();
    curs_set(0);
    nodelay(stdscr, !does_wait);
	cbreak();
    noecho();
    clear();
    
    universe_init(&U, ACORN_NLINES, ACORN_LINES);
    
    while ( is_running ) {
        int     ch;
        
        if ( (U->generation % stride) == 0 ) {
            int         w, h;
            
            getmaxyx(stdscr, h, w);
            wnoutrefresh(stdscr);
            clear();
            universe_print(U, stdscr);
            mvwprintw(stdscr, 0, 0, "Generation %d", U->generation);
            mvwprintw(stdscr, h - 1, 0, "Update every %d", stride); 
            doupdate();
        }
        logmsg(false, "%d,%d\n", U->generation, U->nlive);
        switch ( (ch = getch()) ) {
            case 'q':
            case 'Q':
            case 0x1B:  /* <ESC> */
                is_running = false;
                break;
            case 's':
            case 'S':
                nodelay(stdscr, !(does_wait = !does_wait));
                break;
            case '-':
                stride /= 2;
                if ( stride <= 0 ) stride = 1;
                break;
            case '+':
                stride *= 2;
                if ( stride > 1024 ) stride = 1024;
                break;
            default:
                universe_generation(&U);
                if ( universe_has_dups(U) ) is_running = false;
                break;
        }
    }
    clear();
    refresh();
    endwin();
    
    fprintf(stderr, "Final summary:\n\n");
    universe_summary(U);
    return 0;
}
