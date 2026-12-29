#include "animation.h"
#include "sort_display.h"
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SIDE ANIMATION_MAX_ROWS
#define RESET "\033[0m"
#define MUTED "\033[38;5;245m"
#define CYAN "\033[38;5;80m"
#define EOL RESET "\033[K\n"

static const int palette[SIDE] = {80,215,177,113,75,203,222,147,49,209,141,190,81,211,117,179};
static int event_fd = -1;

typedef struct {
    int first, cpu;
    int values[SIDE*SIDE];
} BlockEvent;
_Static_assert(sizeof(BlockEvent) <= PIPE_BUF, "Atomic display events must fit in a pipe write");

static void block_finished(const Job *job, Range r) {
    BlockEvent e;
    e.first = (int)r.lo;
    e.cpu = sched_getcpu();
    if (e.cpu < 0) { perror("animation CPU"); return; }
    size_t payload = (r.hi-r.lo)*job->n*sizeof(int);
    memcpy(e.values, job->out + r.lo*job->n, payload);
    ssize_t sent;
    size_t bytes = offsetof(BlockEvent,values) + payload;
    do { sent = write(event_fd,&e,bytes); } while (sent < 0 && errno == EINTR);
    if (sent != (ssize_t)bytes) perror("animation event");
}

/* Returns 1 on success, 0 on clean EOF, -1 for an error or truncated message. */
static int read_exact(int fd, void *dest, size_t len) {
    size_t used = 0;
    while (used < len) {
        ssize_t n = read(fd,(char *)dest+used,len-used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { perror("animation read"); return -1; }
        if (!n) return used ? -1 : 0;
        used += (size_t)n;
    }
    return 1;
}

typedef struct {
    size_t n;
    int workers, wide, values[SIDE*SIDE], owner[SIDE], cpu[SIDE], done[SIDE];
    size_t revealed[SIDE];
} Board;

static void worker_label(const Board *b, int id, int active) {
    Range r = partition(b->n,b->workers,id);
    printf("    \033[38;5;%dm▌ W%-2d" RESET " %02zu–%02zu  ",palette[id],id+1,r.lo+1,r.hi);
    if (b->cpu[id] < 0) fputs(MUTED "waiting",stdout);
    else printf("\033[38;5;%dm%s" RESET "  cpu %d",palette[id],
                id == active ? "sweep" : "done",b->cpu[id]);
}

static void frame(const Board *b, const char *mode, int active, int redraw) {
    size_t n=b->n, visible=0;
    if (redraw) printf("\033[%zuA",n+6);
    printf(CYAN "▍ COREBENCH" RESET "   Matrix multiplication" EOL);
    printf("  %zux%zu  " MUTED "·" RESET "  %s  " MUTED "·" RESET "  %d worker%s" EOL,
           n,n,mode,b->workers,b->workers==1?"":"s");
    fputs(EOL,stdout);
    printf("  " MUTED "row ");
    for (size_t j=0;j<n;++j) printf("%5zu",j+1);
    if (b->wide) fputs("    WORKER   ROWS   STATUS",stdout);
    fputs(EOL,stdout);
    for (size_t i=0;i<n;++i) {
        int id=b->owner[i];
        size_t shown=b->revealed[i];
        visible+=shown;
        printf("  \033[38;5;%dm%02zu ▏" RESET,palette[id],i+1);
        for (size_t j=0;j<n;++j) {
            if (j >= shown) fputs(MUTED "    ·" RESET,stdout);
            else if (id==active && j+1==shown)
                printf("\033[48;5;%dm\033[38;5;16m%5d" RESET,palette[id],b->values[i*n+j]);
            else printf("\033[38;5;%dm%5d" RESET,palette[id],b->values[i*n+j]);
        }
        if (b->wide && i<(size_t)b->workers) worker_label(b,(int)i,active);
        fputs(EOL,stdout);
    }
    fputs(EOL,stdout);
    printf("  " CYAN);
    for (size_t j=0;j<16;++j) fputs(j<visible*16/(n*n)?"█":"░",stdout);
    printf(RESET "  %3zu%%  " MUTED "%zu/%zu cells" RESET,visible*100/(n*n),visible,n*n);
    if (active>=0) printf("   \033[38;5;%dmW%d · CPU %d" RESET,palette[active],active+1,b->cpu[active]);
    fputs(EOL,stdout);
}

static int pause_frame(long ms) {
    struct timespec t={0,ms*1000000};
    while (nanosleep(&t,&t)) if (errno!=EINTR) return -1;
    return 0;
}

static int render(int reader, const char *mode, size_t n, int workers) {
    Board b={.n=n,.workers=workers};
    const char *term=getenv("TERM");
    int tty=isatty(STDOUT_FILENO) && (!term || strcmp(term,"dumb"));
    struct winsize win={0};
    if (tty && ioctl(STDOUT_FILENO,TIOCGWINSZ,&win)<0) tty=0;
    int cols=win.ws_col ? win.ws_col : 80;
    b.wide=cols >= (int)(5*n+36);
    if (cols < (int)(5*n+8) || cols < 51 || (win.ws_row && win.ws_row < n+7)) tty=0;
    for (int i=0;i<workers;++i) {
        b.cpu[i]=-1;
        Range r=partition(n,workers,i);
        for (size_t j=r.lo;j<r.hi;++j) b.owner[j]=i;
    }
    if (tty) frame(&b,mode,-1,0);
    else printf("CoreBench | %s | %zux%zu | %d workers\n",mode,n,n,workers);
    if (fflush(stdout)) return -1;
    int seen=0;
    for (;;) {
        BlockEvent e;
        int header=read_exact(reader,&e,offsetof(BlockEvent,values));
        if (!header) break;
        if (header<0 || e.first<0 || (size_t)e.first>=n) return -1;
        int id=b.owner[e.first];
        Range r=partition(n,workers,id);
        size_t size=(r.hi-r.lo)*n*sizeof(int);
        if (r.lo!=(size_t)e.first || b.done[id] || read_exact(reader,e.values,size)!=1) return -1;
        memcpy(b.values+r.lo*n,e.values,size);
        b.cpu[id]=e.cpu;
        if (tty) {
            /* A diagonal sweep reveals a completed block. Only the display sleeps. */
            size_t steps=n+(r.hi-r.lo)-1;
            for (size_t step=1;step<=steps;++step) {
                for (size_t row=r.lo;row<r.hi;++row) {
                    size_t offset=row-r.lo, count=step>offset ? step-offset : 0;
                    b.revealed[row]=count<n ? count : n;
                }
                frame(&b,mode,id,1);
                if (fflush(stdout) || pause_frame(48)) return -1;
            }
        } else printf("block mode=%s worker=%d rows=%zu-%zu done\n",mode,id+1,r.lo+1,r.hi);
        b.done[id]=1;
        ++seen;
    }
    if (seen!=workers) { fprintf(stderr,"Animation received %d of %d blocks\n",seen,workers); return -1; }
    if (tty) frame(&b,mode,-1,1);
    return fflush(stdout) ? -1 : 0;
}

static int close_checked(int fd) {
    if (!close(fd)) return 0;
    perror("close animation pipe");
    return -1;
}
int animation_begin(Animation *a, const char *mode, const Job *job, int workers) {
    int fd[2];
    if (fflush(stdout) || pipe(fd)) { perror("animation start"); return -1; }
    pid_t display = fork();
    if (display == 0) {
        if (close_checked(fd[1])) _exit(1);
        int rc = job->task == MATRIX ? render(fd[0], mode, job->n, workers)
                                     : render_sort(fd[0], mode, job, workers);
        if (close_checked(fd[0])) rc = -1;
        _exit(rc ? 1 : 0);
    }
    if (display < 0) {
        perror("animation fork");
        close_checked(fd[0]); close_checked(fd[1]); return -1;
    }
    /* The parent retains a reader until all writers finish. If the display exits
       early, the bounded stream (under 4 KiB) still cannot block or SIGPIPE. */
    *a = (Animation){fd[0], fd[1], display};
    event_fd = fd[1];
    if (job->task == MATRIX) observe_matrix_blocks(block_finished);
    else begin_sort_events(fd[1]);
    return 0;
}

int animation_end(Animation *a) {
    observe_matrix_blocks(NULL);
    observe_sort(NULL);
    event_fd = -1;
    int failed = close_checked(a->writer);
    if (close_checked(a->reader)) failed = -1;
    int status;
    pid_t done;
    do { done = waitpid(a->display, &status, 0); } while (done < 0 && errno == EINTR);
    if (done < 0) { perror("wait for display"); return -1; }
    return failed || !WIFEXITED(status) || WEXITSTATUS(status) ? -1 : 0;
}
