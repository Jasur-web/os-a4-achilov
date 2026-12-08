#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_MARKETS  256
#define NAME_LEN     32
#define THREADS_PER_PROC 3

typedef struct {
    char   name[NAME_LEN];
    double demand;
    double tariff;
    double logistics;
    double competition;
    double growth;
    double score;
} Market;

static int write_all(int fd, const void *buf, size_t n)
{
    const char *p = buf;
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

static int read_all(int fd, void *buf, size_t n)
{
    char *p = buf;
    while (n > 0) {
        ssize_t r = read(fd, p, n);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

static double clamp(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static double compute_score(const Market *m)
{
    double tariff_pts = 100.0 - clamp(m->tariff, 0, 30) * 100.0 / 30.0;
    return 0.35 * m->demand
         + 0.25 * m->growth
         + 0.15 * (100.0 - m->logistics)
         + 0.15 * (100.0 - m->competition)
         + 0.10 * tariff_pts;
}

static pthread_mutex_t done_lock = PTHREAD_MUTEX_INITIALIZER;
static int done_count = 0;

typedef struct {
    Market *m;
    int start, end;
    int tid, nthreads;
} ThreadArg;

static void *score_worker(void *arg)
{
    ThreadArg *a = arg;
    for (int i = a->start + a->tid; i < a->end; i += a->nthreads) {
        a->m[i].score = compute_score(&a->m[i]);
        pthread_mutex_lock(&done_lock);
        done_count++;
        pthread_mutex_unlock(&done_lock);
    }
    return NULL;
}

static void run_child(Market *m, int start, int end, int wfd)
{
    pthread_t th[THREADS_PER_PROC];
    ThreadArg args[THREADS_PER_PROC];

    for (int t = 0; t < THREADS_PER_PROC; t++) {
        args[t] = (ThreadArg){ m, start, end, t, THREADS_PER_PROC };
        if (pthread_create(&th[t], NULL, score_worker, &args[t]) != 0) {
            perror("pthread_create");
            _exit(2);
        }
    }
    for (int t = 0; t < THREADS_PER_PROC; t++)
        pthread_join(th[t], NULL);

    fprintf(stderr, "  [bola PID %d] %d ta bozor hisoblandi (%d thread)\n",
            getpid(), done_count, THREADS_PER_PROC);

    if (write_all(wfd, &m[start], (size_t)(end - start) * sizeof(Market)) < 0) {
        perror("write(pipe)");
        _exit(3);
    }
    close(wfd);
    _exit(0);
}

static int load_markets(const char *path, Market *out)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) { perror("open"); return -1; }

    struct stat st;
    if (fstat(fd, &st) < 0) { perror("fstat"); close(fd); return -1; }

    char *buf = malloc((size_t)st.st_size + 1);
    if (!buf) { close(fd); return -1; }
    if (read_all(fd, buf, (size_t)st.st_size) < 0 && st.st_size > 0) {
        perror("read"); free(buf); close(fd); return -1;
    }
    buf[st.st_size] = '\0';
    close(fd);

    int count = 0, first = 1;
    char *save = NULL;
    for (char *line = strtok_r(buf, "\r\n", &save); line;
         line = strtok_r(NULL, "\r\n", &save)) {
        if (first) { first = 0; continue; }
        if (line[0] == '#' || line[0] == '\0') continue;
        if (count >= MAX_MARKETS) break;

        Market *m = &out[count];
        memset(m, 0, sizeof(*m));
        if (sscanf(line, "%31[^,],%lf,%lf,%lf,%lf,%lf", m->name,
                   &m->demand, &m->tariff, &m->logistics,
                   &m->competition, &m->growth) == 6)
            count++;
        else
            fprintf(stderr, "Ogohlantirish: noto'g'ri qator: %s\n", line);
    }
    free(buf);
    return count;
}

static int cmp_desc(const void *a, const void *b)
{
    double x = ((const Market *)a)->score, y = ((const Market *)b)->score;
    return (x < y) - (x > y);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "data/markets.csv";
    int workers = argc > 2 ? atoi(argv[2]) : 4;
    int top     = argc > 3 ? atoi(argv[3]) : 5;

    static Market markets[MAX_MARKETS];
    int count = load_markets(path, markets);
    if (count <= 0) {
        fprintf(stderr, "Bozor ma'lumotlari topilmadi: %s\n", path);
        return 1;
    }
    if (workers < 1) workers = 1;
    if (workers > count) workers = count;
    if (top < 1) top = 1;
    if (top > count) top = count;

    int chunk = (count + workers - 1) / workers;
    int rfd[MAX_MARKETS], starts[MAX_MARKETS], ends[MAX_MARKETS];
    pid_t pids[MAX_MARKETS];
    int nproc = 0;

    printf("Export Market Finder: %d ta bozor, %d ta jarayon\n", count, workers);

    for (int w = 0; w < workers; w++) {
        int s = w * chunk, e = s + chunk > count ? count : s + chunk;
        if (s >= count) break;

        int fds[2];
        if (pipe(fds) < 0) { perror("pipe"); return 1; }

        pid_t pid = fork();
        if (pid < 0) { perror("fork"); return 1; }

        if (pid == 0) {
            close(fds[0]);
            for (int k = 0; k < nproc; k++)
                close(rfd[k]);
            run_child(markets, s, e, fds[1]);
        }

        close(fds[1]);
        rfd[nproc] = fds[0];
        starts[nproc] = s;
        ends[nproc] = e;
        pids[nproc] = pid;
        nproc++;
    }

    int failed = 0;
    for (int k = 0; k < nproc; k++) {
        if (read_all(rfd[k], &markets[starts[k]],
                     (size_t)(ends[k] - starts[k]) * sizeof(Market)) < 0) {
            fprintf(stderr, "Xato: PID %d dan ma'lumot to'liq kelmadi\n", pids[k]);
            failed = 1;
        }
        close(rfd[k]);

        int status;
        waitpid(pids[k], &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "Xato: bola PID %d xato bilan tugadi\n", pids[k]);
            failed = 1;
        }
    }
    if (failed) return 1;

    qsort(markets, (size_t)count, sizeof(Market), cmp_desc);

    int rep = open("report.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (rep < 0) { perror("open(report.txt)"); return 1; }

    printf("\nEng yaxshi %d ta bozor:\n", top);
    printf("%-4s %-18s %s\n", "#", "Mamlakat", "Ball");
    dprintf(rep, "Export Market Finder - hisobot\n\n");
    for (int i = 0; i < top; i++) {
        printf("%-4d %-18s %.2f\n", i + 1, markets[i].name, markets[i].score);
        dprintf(rep, "%d. %s - %.2f\n", i + 1, markets[i].name, markets[i].score);
    }
    close(rep);
    printf("\nHisobot 'report.txt' fayliga yozildi.\n");
    return 0;
}
