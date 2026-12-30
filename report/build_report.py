"""Rebuild the standalone benchmark summary for the supplied run. Edit team.json for team details."""
import csv
import json
from pathlib import Path
from xml.sax.saxutils import escape
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.utils import simpleSplit
from reportlab.pdfgen.canvas import Canvas
from reportlab.platypus import Paragraph

root=Path(__file__).resolve().parents[1]
team=json.loads((root/'report/team.json').read_text())
with (root/'results/summary.csv').open() as f:
    data=list(csv.DictReader(f))
out=root/'report/Benchmark_Summary.pdf'
c=Canvas(str(out),pagesize=A4)
c.setTitle('Parallel Matrix Multiplication Benchmark')
c.setAuthor('UCP CSCS3551 | Project 5')
W,H=A4
ink='#172e42'; teal='#126762'; muted='#475c6c'; faint='#dfebea'; pale='#f2f6f7'
def rect(x,y,w,h,fill):
    c.setFillColor(colors.HexColor(fill)); c.rect(x,y,w,h,fill=1,stroke=0)
def line(x,y,x2,y2,color=faint):
    c.setStrokeColor(colors.HexColor(color)); c.line(x,y,x2,y2)
def txt(x,y,s,size=10,font='Helvetica',color=ink):
    c.setFillColor(colors.HexColor(color)); c.setFont(font,size); c.drawString(x,y,s)
def para(y,s,x=44,width=507,size=10.6,leading=15,color=ink):
    style=ParagraphStyle('body',fontName='Helvetica',fontSize=size,leading=leading,textColor=colors.HexColor(color))
    p=Paragraph(s,style); _,h=p.wrap(width,700); p.drawOn(c,x,y-h); return y-h-9
def sub(y,s):
    txt(44,y-14,s,14,'Helvetica-Bold',teal);return y-24
def start(n,tag,title):
    txt(44,H-40,'UCP    /    OPERATING SYSTEMS LAB    /    CSCS3551',9,'Helvetica-Bold',teal)
    line(44,H-51,W-44,H-51)
    line(44,40,W-44,40)
    txt(44,25,'Project 5   /   Parallel Matrix Multiplication Benchmark',8,color=muted)
    txt(W-75,25,f'{n}  /  7',8,color=muted)
    txt(44,H-86,tag.upper(),9,'Helvetica-Bold',teal)
    txt(44,H-120,title,25,'Helvetica-Bold')
    return H-139
def table(y,headers,rows,widths,fs=9.4):
    x=44
    for idx,row in enumerate([headers]+rows):
        chunks=[simpleSplit(str(v),'Helvetica-Bold' if idx==0 else 'Helvetica',fs,w-14) or [''] for v,w in zip(row,widths)]
        ht=max(map(len,chunks))*(fs+3)+12
        rect(x,y-ht,sum(widths),ht,teal if idx==0 else (pale if idx%2 else '#ffffff'))
        left=x
        for col,w in zip(chunks,widths):
            for j,s in enumerate(col):
                txt(left+7,y-9-fs-j*(fs+3),s,fs,'Helvetica-Bold' if idx==0 else 'Helvetica','#ffffff' if idx==0 else ink)
            left+=w
        y-=ht
        line(x,y,x+sum(widths),y)
    return y-12
def code(y,s):
    lines=s.splitlines(); ht=14*len(lines)+16
    rect(44,y-ht,507,ht,pale)
    for i,v in enumerate(lines):txt(54,y-17-i*14,v,9,'Courier',ink)
    return y-ht-12
def end(y):
    if y < 48: raise ValueError(f'Page overflow: {y}')
    c.showPage()

y=start(1,'Semester project · Team report','Parallel Matrix Multiplication')
txt(44,y-12,'Benchmark',26,'Helvetica-Bold'); y-=36
y=para(y,'Comparing serial C, forked processes and POSIX threads on two workloads.',size=14,leading=20,color=muted)
y=sub(y-16,'Group members')
y=table(y,['Member','GitHub account','Assigned module'],[[s['name'],s['github'],{'A':'A · Processes and IPC','B':'B · Threads and synchronization','C':'C · Affinity, testing and analysis'}[s['module']]] for s in team],[135,135,237])
y=sub(y-10,'Introduction')
y=para(y,'The benchmark asks how much parallelism helps when the same input and arithmetic are used in every mode. Matrix multiplication assigns whole rows to workers. Merge sort assigns contiguous chunks and finishes with a merge in the coordinator. Both workloads verify the complete output against the serial calculation.')
y=sub(y-10,'Results at a glance')
y=table(y,['Executed on Linux','Recorded outcome'],[['Validation','10 integration, 6 animation and 4 process tests passed.'],['Benchmark grid','16 workload/worker configurations, three repetitions each.'],['Largest workloads','800 × 800 matrices and a 5,000,000-integer merge sort.']],[167,340])
y=para(y-6,'University of Central Punjab · Faculty of Information Technology',size=10,color=muted)
end(y)

y=start(2,'Design','How data moves')
y=para(y,'The CLI generates one input from a fixed seed and computes the serial reference. It runs the selected parallel modes in sequence. Each uses the same partition function and numerical kernel.')
# Flow: fork / pthread branches, different return mechanisms, shared verifier.
def box(x,top,w,h,label,detail):
    rect(x,top-h,w,h,pale);txt(x+8,top-17,label,10,'Helvetica-Bold',teal)
    txt(x+8,top-32,detail,8.5,color=muted)
def down(x,top,bottom):
    line(x,top,x,bottom,teal);line(x,bottom,x-3,bottom+5,teal);line(x,bottom,x+3,bottom+5,teal)
t=y-5
box(183,t,225,44,'Coordinator','Generate input and serial reference')
line(295,t-44,295,t-54,teal);line(160,t-54,429,t-54,teal)
down(160,t-54,t-74);down(429,t-54,t-74)
box(44,t-74,236,44,'Child processes / fork()','One child and one private pipe per block')
box(315,t-74,236,44,'Worker threads / pthread_create()','Disjoint outputs and a shared progress counter')
down(160,t-118,t-141);down(429,t-118,t-141)
box(44,t-141,236,44,'Parent receives blocks','Read each pipe, close descriptors and reap')
box(315,t-141,236,44,'Coordinator releases barrier','Count arrivals, release threads and join')
line(160,t-185,160,t-197,teal);line(429,t-185,429,t-197,teal);line(160,t-197,429,t-197,teal)
down(295,t-197,t-216);box(165,t-216,260,44,'Coordinator verifies output','Merge sorted chunks if needed, then compare')
y=t-278
y=sub(y,'Partitioning and matrix multiplication')
y=para(y,'For n rows and w workers, each worker receives floor(n/w) rows. The first n mod w workers each receive one additional row. For seven rows and three workers the ranges are [0,3), [3,5) and [5,7). The half-open ranges cover every row exactly once.')
y=para(y,'The program transposes matrix B once before timing. A worker calculates each output cell as a dot product between a row of A and the corresponding row of transposed B. Inputs are integers from -9 to 9. Even at the 2,048-row limit, the absolute cell sum is at most 165,888.')
y=sub(y,'Merge sort')
y=para(y,'Each worker copies its input range and sorts it with recursive merge sort and a scratch buffer. The coordinator combines neighboring runs in rounds, carrying an unmatched run forward. With nine workers the last run remains valid while the first eight combine. Disjoint scratch ranges let threads sort concurrently.')
end(y)

y=start(3,'Implementation','Operating system concepts')
y=sub(y,'Processes and pipes  /  src/process.c')
y=para(y,'The parent records each child PID and keeps the read end of its pipe. Each child closes inherited reader descriptors, pins itself, computes its block and writes a trace header plus the block. The transfer loop advances until the full payload arrives, retrying interrupted operations.')
y=code(y,'pid_t pid = fork();\n/* ... parent drains result pipes before reaping ... */\ndo { done = waitpid(pids[i], &status, 0); } while (done < 0 && errno == EINTR);')
y=para(y,'A full pipe can block a writer. Draining all result pipes before waiting allows large blocks to finish. The parent also drains and reaps children already started if a later pipe or fork fails.')
y=sub(y,'Threads, mutex and barrier  /  src/threads.c')
y=code(y,'pthread_check(pthread_mutex_lock(&team->lock), "mutex lock");\nteam->completed += r.hi - r.lo;\npthread_check(pthread_mutex_unlock(&team->lock), "mutex unlock");')
y=para(y,'Only the progress update needs the mutex. Each worker posts one arrival token and blocks on a release token. The coordinator waits for every started worker, posts one release token per worker and joins them. A partial launch uses the number actually started, so the barrier can still finish.')
y=code(y,'post(&team->arrived);\nwait_token(&team->release);')
y=sub(y,'CPU affinity and elapsed time  /  src/common.c and src/main.c')
y=para(y,'get_nprocs() provides the online CPU count. sched_getaffinity() supplies the allowed IDs. Each worker selects a distinct allowed ID, pins itself with sched_setaffinity() and records sched_getcpu(). The two-worker trace in results/demo.txt shows a distinct PID per child and a shared PID with distinct TIDs for the threads.')
y=para(y,'clock_gettime(CLOCK_MONOTONIC) measures elapsed wall time. The serial coordinator uses its inherited affinity mask. Worker startup, pinning and completion are included in the parallel interval.')
end(y)

y=start(4,'Experiment 01','Matrix multiplication results')
y=para(y,'Linux x86-64, kernel 6.18.64, glibc 2.41 and GCC 14.2.0. The build used -O2 -std=c11 -Wall -Wextra -pthread. Nine online CPUs were available to this process (IDs 0-8). Seed 42 and three repetitions were used at each setting.')
y=para(y,'Times below are median milliseconds. Each serial column uses one thread and is measured again alongside the parallel modes for that row. Speed-up is the ratio of the serial median to the parallel median. Each parallel output passed an element-by-element reference check.')
def numbers(which):
    return [[r['size'],r['workers'],*[f"{1000*float(r[k]):.2f}" for k in ('serial_s','process_s','thread_s')],*[f"{float(r[k]):.2f}×" for k in ('process_speedup','thread_speedup')]] for r in data if r['task']==which]
hdr=['Size','Workers','Serial ms','Proc. ms','Thread ms','Proc. gain','Thread gain']
y=table(y,hdr,numbers('matrix'),[62,50,75,75,83,79,83],9.2)
y=sub(y,'Reading the results')
y=para(y,'With four workers, threads were slower than serial on the 200- and 400-row cases. On the 800-row case, each worker had more arithmetic to do per launch, and both parallel versions were faster than serial.')
y=para(y,'The serial baseline varies across rows. For example, the 800-row baseline spans roughly 216-242 ms. Three timed repetitions and a fixed serial-first execution order limit conclusions about small differences. Scheduling, cache state and first-touch allocation can affect elapsed time.')
end(y)

y=start(5,'Experiment 02','Sorting five million integers')
y=para(y,'Each mode starts from the same signed, seeded integers. The sort kernel copies its range into a writable buffer within the timing interval. Each parallel run returns the same five million integers, in the same order, as the independent execution of serial merge sort.')
sortrows=numbers('sort')
y=table(y,['Workers','Serial ms','Proc. ms','Thread ms','Proc. gain','Thread gain'],[row[1:] for row in sortrows],[64,85,85,91,88,94],9.5)
y=sub(y,'Why nine workers yield less than nine times the speed')
y=para(y,'At nine workers, threads took 237.29 ms and processes took 272.64 ms. The serial median was 650.62 ms. These times correspond to 2.74× and 2.39× speed-up. The process version sends all five million output integers back through pipes, about 20 MB of payload on this build.')
y=para(y,'Only chunk sorting runs in parallel. The coordinator still merges the chunks, and the last merge touches the entire array. All workers also move data through memory. The recorded timings include these costs, plus thread or process creation and CPU pinning. Individual cost components were not separately profiled.')
y=sub(y,'What the timer covers')
y=table(y,['Inside timed interval','Outside timed interval'],[['Worker creation, pinning, compute, progress updates and synchronization','Input generation, allocation requests, matrix transposition and output sentinel initialization'],['Process transfers, waits, thread joins and final sort merges','Output printing, validation and CSV/report generation']],[253,254])
y=sub(y,'Reproducing a row')
y=code(y,'./bench sort --count 5000000 --workers 9 --mode all\npython3 tests/benchmark.py --repeats 3 --out my-results')
y=para(y,'The first command runs one comparison. The second repeats the full grid and writes raw observations, medians and environment details to my-results/. Use ./bench cpus to check which worker counts your system supports.')
end(y)

y=start(6,'Verification','Tests and failure handling')
y=para(y,'All ten integration tests and six animation tests passed with make test. The four process-specific checks also passed. The small matrix and sort cases use independent expected values; the two stress cases compare complete outputs against the serial result.')
rows=[
('01','Worked 2 × 2 matrix','All modes returned [19, 22, 43, 50].'),
('02','Uneven matrix partition','7 rows and 3 workers matched a Python dot-product calculation.'),
('03','Uneven merge sort','101 elements in each mode matched Python sorted().'),
('04','Invalid input','Eight malformed/out-of-range invocations returned errors.'),
('05','Singleton','One matrix cell and one sort element passed in all modes.'),
('06','Restricted CPU set','CPUs 7 and 8 were selected. Distinct process PIDs and thread IDs matched the traced worker layout.'),
('07','Large result pipes','800 × 800 product completed and matched the reference.'),
('08','Sort stress','Both parallel outputs matched all 5,000,000 serial values.'),
('09','Lost progress update','Observed 1 of 2 with the mutex off, 2 of 2 with it on.'),
('10','Partial process launch','A five-descriptor limit forced the second pipe to fail. The program reported failure and exited within the test timeout.')]
y=table(y,['Test','Case','Observed result · PASS'],rows,[40,144,323],9.3)
y=sub(y,'Why the mutex test loses one update')
y=para(y,'Two workers both read zero before either stores its increment. Each then writes one, so two completions produce a final count of one. The test forces this order using a rendezvous between the read and write. Each individual access is atomic; the combined update requires exclusion. The protected run locks around the entire update and records two.')
y=para(y,'The standalone demonstration isolates the progress counter. Production workers always use the mutex. They write disjoint output blocks, so correct matrix cells alone would not detect a lost progress update.')
end(y)

y=start(7,'Team and sources','Contributions and viva')
y=para(y,'The team integrated a generated reference implementation through separate module branches. The following table lists the module responsibilities. The pull requests record the implementation and testing history.')
y=table(y,['Owner','Module','Contribution record'],[[s['name'],s['module'],s['contribution']] for s in team],[102,49,356])
y=sub(y,'Design challenges addressed')
y=para(y,'Large child outputs required draining pipes before reaping. Uneven partitions required a shared range function for computation and reassembly. Restricted affinity masks required mapping worker indices to allowed CPU IDs. Partial worker startup required a barrier count based on successful starts.')
y=sub(y,'Ten-minute walkthrough')
y=table(y,['Time','Speaker','Demonstration'],[['0-2 min','Module C','Build, list CPUs, multiply the known matrix and check its four values.'],['2-4 min','Module A','Trace a child PID, a row block and its pipe. Explain the order of read and wait.'],['4-7 min','Module B','Trace thread IDs, show the arrival/release barrier and run the lost-update demo.'],['7-10 min','All members','Run merge sort, interpret a speed-up row and answer individual questions.']],[66,88,353],9.2)
y=sub(y,'References and evidence')
for s in ['University of Central Punjab, CSCS3551 Operating Systems (Lab) semester project handout, sections 3-8.','Linux man-pages project. <link href="https://man7.org/linux/man-pages/man7/pipe.7.html" color="#126762">pipe(7)</link>, <link href="https://man7.org/linux/man-pages/man2/sched_setaffinity.2.html" color="#126762">sched_setaffinity(2)</link> and <link href="https://man7.org/linux/man-pages/man7/sem_overview.7.html" color="#126762">sem_overview(7)</link>.','Recorded evidence in the repository: results/raw.csv, summary.csv, environment.txt, build.txt, tests.txt and demo.txt.']:
    y=para(y,s,size=9.5,leading=13)
end(y)
c.save()
