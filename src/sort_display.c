#include "animation.h"
#include "sort_display.h"
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define CAP ANIMATION_MAX_ROWS
#define END "\033[0m\033[K\n"
#define RESET "\033[0m"
#define DIM "\033[38;5;245m"
#define TEAL "\033[38;5;80m"

typedef struct {
    int kind, origin, lo, mid, hi, cpu, output[CAP];
} Event;
/* n-1 merges across both phases, followed or interleaved with w chunk signals. */
_Static_assert((2*CAP-1)*sizeof(Event) <= PIPE_BUF, "demo events must fit in a Linux pipe");
static int sink;

static void send_sort(enum sort_stage kind, size_t origin, size_t lo, size_t mid,
                      size_t hi, const int *values) {
    Event e = {.kind=kind, .origin=(int)origin, .lo=(int)lo, .mid=(int)mid,
               .hi=(int)hi, .cpu=sched_getcpu()};
    if (e.cpu < 0) { perror("sort demo CPU"); return; }
    memcpy(e.output,values+lo,(hi-lo)*sizeof(int));
    ssize_t sent;
    do { sent=write(sink,&e,sizeof e); } while (sent<0 && errno==EINTR);
    if (sent!=(ssize_t)sizeof e) perror("sort demo write");
}
void begin_sort_events(int writer) {
    sink=writer;
    observe_sort(send_sort);
}

static const int colors[CAP]={80,215,177,113,75,203,222,147,49,209,141,190,81,211,117,179};
typedef struct {
    int n, workers, width, cpu[CAP], done[CAP], owner[CAP];
    int values[CAP], tags[CAP], local[CAP], merges, completed;
    const char *mode;
} Scene;

static void value(int v,int owner,int width,int head) {
    if (head) printf("\033[48;5;%dm\033[38;5;16m",colors[owner]);
    else printf("\033[38;5;%dm",colors[owner]);
    printf("%*d" RESET " ",width,v);
}
static void numbers(const char *label,const int *values,const int *tags,int lo,int hi,
                    int next,int width) {
    printf("  " DIM "%-8s" RESET,label);
    for (int i=lo;i<hi;++i) value(values[i],tags[i],width,i==next);
    fputs(END,stdout);
}

static void draw(const Scene *s,const Event *e,int owner,int redraw,int emitted,
                 const int *newtags,int left,int right,int finished) {
    if (redraw) printf("\033[%dA",s->workers+10);
    printf(TEAL "▍ COREBENCH" RESET "   Parallel merge sort" END);
    printf("  %d values  " DIM "·" RESET "  %s  " DIM "·" RESET "  %d worker%s" END,
           s->n,s->mode,s->workers,s->workers==1?"":"s");
    fputs(END,stdout);
    for (int i=0;i<s->workers;++i) {
        Range r=partition(s->n,s->workers,i);
        printf("  \033[38;5;%dm▌ W%-2d" RESET "  ",colors[i],i+1);
        for (size_t j=r.lo;j<r.hi;++j) value(s->local[j],i,s->width,0);
        if (s->done[i]) printf(DIM " sorted · CPU %d",s->cpu[i]);
        else if (e && e->kind==LOCAL_MERGE && owner==i) fputs(" sorting",stdout);
        fputs(END,stdout);
    }
    fputs(END,stdout);
    if (finished) fputs(TEAL "  SORTED ARRAY" END,stdout);
    else if (!e) fputs("  Input divided into worker chunks" END,stdout);
    else if (e->kind==CHUNK_DONE) printf("  Worker %d finished its chunk" END,owner+1);
    else if (e->kind==LOCAL_MERGE) printf("  Worker %d  " DIM "/ local merge" END,owner+1);
    else printf(TEAL "  Coordinator" RESET "  / merge runs %d–%d and %d–%d" END,
                e->lo+1,e->mid,e->mid+1,e->hi);
    if (e && e->kind!=CHUNK_DONE && !finished) {
        numbers("Left",s->values,s->tags,e->lo,e->mid,left,s->width);
        numbers("Right",s->values,s->tags,e->mid,e->hi,right,s->width);
        numbers("Output",e->output,newtags,0,emitted,-1,s->width);
    } else {
        fputs(END,stdout);
        if (finished) numbers("Result",s->values,s->tags,0,s->n,-1,s->width);
        else fputs(END,stdout);
        fputs(END,stdout);
    }
    fputs(END,stdout);
    printf("  " DIM "Workers sorted  " RESET "%d/%d     " DIM "Coordinator merges  " RESET "%d/%d" END,
           s->completed,s->workers,s->merges,s->workers-1);
}
static int delay(int ms) {
    if (fflush(stdout)) return -1;
    struct timespec t={0,ms*1000000L};
    while (nanosleep(&t,&t)) if (errno!=EINTR) return -1;
    return 0;
}
static int receive(int reader,Event *e) {
    size_t used=0;
    while (used<sizeof *e) {
        ssize_t n=read(reader,(char *)e+used,sizeof *e-used);
        if (n<0 && errno==EINTR) continue;
        if (n<0) { perror("sort demo read"); return -1; }
        if (!n) return used ? -1 : 0;
        used+=(size_t)n;
    }
    return 1;
}
int render_sort(int reader,const char *mode,const Job *job,int workers) {
    Scene s={.n=(int)job->n,.workers=workers,.width=2,.mode=mode};
    memcpy(s.values,job->a,job->n*sizeof(int));
    memcpy(s.local,job->a,job->n*sizeof(int));
    for (int i=0;i<workers;++i) {
        Range r=partition(job->n,workers,i);
        for (size_t j=r.lo;j<r.hi;++j) {
            s.owner[j]=s.tags[j]=i;
            int len=snprintf(NULL,0,"%d",s.values[j]);
            if (len>s.width) s.width=len;
        }
    }
    const char *term=getenv("TERM");
    struct winsize win={0};
    int tty=isatty(STDOUT_FILENO) && (!term || strcmp(term,"dumb")) &&
            ioctl(STDOUT_FILENO,TIOCGWINSZ,&win)==0;
    int cols=win.ws_col ? win.ws_col : 80;
    int chunk_width=(int)partition(s.n,workers,0).hi*(s.width+1);
    if (cols<55 || cols<11+s.n*(s.width+1) || cols<30+chunk_width ||
        (win.ws_row && win.ws_row<workers+11)) tty=0;
    if (tty) { draw(&s,NULL,0,0,0,NULL,0,0,0); if (delay(200)) return -1; }
    else printf("CoreBench | sort | %s | %d integers | %d workers\n",mode,s.n,workers);
    int local_merges=0, status;
    Event e;
    while ((status=receive(reader,&e))==1) {
        if (e.lo<0 || e.lo>=e.hi || e.hi>s.n || e.origin<0 || e.origin>=s.n ||
            e.kind<LOCAL_MERGE || e.kind>FINAL_MERGE) return -1;
        int id=s.owner[e.origin];
        if (e.kind==CHUNK_DONE) {
            Range r=partition(s.n,workers,id);
            if (s.done[id] || (int)r.lo!=e.lo || (int)r.hi!=e.hi ||
                memcmp(s.values+e.lo,e.output,(e.hi-e.lo)*sizeof(int))) return -1;
            s.done[id]=1; s.cpu[id]=e.cpu; ++s.completed;
            if (tty) { draw(&s,&e,id,1,0,NULL,0,0,0); if (delay(95)) return -1; }
        } else {
            if (e.mid<=e.lo || e.mid>=e.hi) return -1;
            if (e.kind==FINAL_MERGE && s.completed!=workers) return -1;
            int left=e.lo,right=e.mid,tags[CAP]={0};
            if (tty) { draw(&s,&e,id,1,0,tags,left,right,0); if (delay(80)) return -1; }
            for (int k=0;k<e.hi-e.lo;++k) {
                int take=(right==e.hi || (left<e.mid && s.values[left]<=s.values[right])) ? left++ : right++;
                if (s.values[take]!=e.output[k]) return -1;
                tags[k]=s.tags[take];
                if (tty) {
                    draw(&s,&e,id,1,k+1,tags,left,right,0);
                    if (delay(e.kind==FINAL_MERGE ? 105 : 60)) return -1;
                }
            }
            memcpy(s.values+e.lo,e.output,(e.hi-e.lo)*sizeof(int));
            memcpy(s.tags+e.lo,tags,(e.hi-e.lo)*sizeof(int));
            if (e.kind==LOCAL_MERGE) {
                memcpy(s.local+e.lo,e.output,(e.hi-e.lo)*sizeof(int)); ++local_merges;
            } else ++s.merges;
        }
        if (!tty) {
            const char *type=e.kind==LOCAL_MERGE?"local":e.kind==CHUNK_DONE?"chunk":"merge";
            printf("sort-event=%s owner=%d lo=%d mid=%d hi=%d values=",type,id+1,e.lo,e.mid,e.hi);
            for (int i=0;i<e.hi-e.lo;++i) printf("%s%d",i?",":"",e.output[i]);
            putchar('\n');
        }
    }
    if (status<0 || s.completed!=workers || s.merges!=workers-1 || local_merges!=s.n-workers)
        return -1;
    if (tty) draw(&s,NULL,0,1,0,NULL,0,0,1);
    else {
        printf("sorted");
        for (int i=0;i<s.n;++i) printf(" %d",s.values[i]);
        putchar('\n');
    }
    return fflush(stdout) ? -1 : 0;
}
