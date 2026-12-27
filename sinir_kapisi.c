#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#else
#define _POSIX_C_SOURCE 199309L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>

#define BOYUT_SAYISI 5
#define SORGU_SAYISI 2000
#define DP2B_SINIR (256.0 * 1024 * 1024)

int BOYUTLAR[BOYUT_SAYISI] = { 100, 1000, 5000, 10000, 50000 };

typedef struct {
    int id;
    char plaka[16];
    int varis;
    int oncelik;
    int islem;
    int maliyet;
    int peron_bas;
    int peron_bit;
} Tir;

typedef struct { int id, agirlik, deger; } Yuk;
typedef struct { int id, bas, bit, agirlik; } Aralik;
typedef struct { double deger; int agirlik, adet; } Sonuc;

Tir *tirlar = NULL;
Yuk *yukler = NULL;
int tir_sayisi = 0, yuk_sayisi = 0;


// Bellek olcumu

size_t bellek_su_an = 0, bellek_tepe = 0;

void *ayir_dene(size_t n)
{
    size_t *p = (size_t *)malloc(n + sizeof(size_t));
    if (p == NULL) return NULL;
    *p = n;
    bellek_su_an += n;
    if (bellek_su_an > bellek_tepe) bellek_tepe = bellek_su_an;
    return p + 1;
}

void *ayir(size_t n)
{
    void *p = ayir_dene(n);
    if (p == NULL) { printf("Bellek yetersiz!\n"); exit(1); }
    return p;
}

void birak(void *p)
{
    size_t *q;
    if (p == NULL) return;
    q = (size_t *)p - 1;
    bellek_su_an -= *q;
    free(q);
}

// Zaman olcumu (saniye)
double zaman(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / f.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
#endif
}

int metin_karsilastir(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}


// MERGE SORT

typedef int (*Karsilastir)(const void *, const void *);

void merge_sort_rek(char *a, char *gecici, int sol, int sag, int boyut, Karsilastir kars)
{
    int orta, i, j, k;
    if (sag - sol < 2) return;
    orta = (sol + sag) / 2;
    merge_sort_rek(a, gecici, sol, orta, boyut, kars);
    merge_sort_rek(a, gecici, orta, sag, boyut, kars);

    i = sol; j = orta; k = sol;
    while (i < orta && j < sag) {
        if (kars(a + i * boyut, a + j * boyut) <= 0)
            memcpy(gecici + (k++) * boyut, a + (i++) * boyut, boyut);
        else
            memcpy(gecici + (k++) * boyut, a + (j++) * boyut, boyut);
    }
    while (i < orta) memcpy(gecici + (k++) * boyut, a + (i++) * boyut, boyut);
    while (j < sag)  memcpy(gecici + (k++) * boyut, a + (j++) * boyut, boyut);
    memcpy(a + sol * boyut, gecici + sol * boyut, (sag - sol) * boyut);
}

void merge_sort(void *dizi, int n, int boyut, Karsilastir kars)
{
    char *gecici;
    if (n < 2) return;
    gecici = (char *)ayir((size_t)n * boyut);
    merge_sort_rek((char *)dizi, gecici, 0, n, boyut, kars);
    birak(gecici);
}

int kars_varis(const void *a, const void *b)   { return ((Tir *)a)->varis - ((Tir *)b)->varis; }
int kars_oncelik(const void *a, const void *b) { return ((Tir *)b)->oncelik - ((Tir *)a)->oncelik; }
int kars_id(const void *a, const void *b)      { return ((Tir *)a)->id - ((Tir *)b)->id; }
int kars_plaka(const void *a, const void *b)   { return metin_karsilastir(((Tir *)a)->plaka, ((Tir *)b)->plaka); }
int kars_bitis(const void *a, const void *b)   { return ((Aralik *)a)->bit - ((Aralik *)b)->bit; }

/* deger/agirlik orani buyuk olan once */
int kars_oran(const void *a, const void *b)
{
    long long x = (long long)((Yuk *)a)->deger * ((Yuk *)b)->agirlik;
    long long y = (long long)((Yuk *)b)->deger * ((Yuk *)a)->agirlik;
    return (x < y) - (x > y);
}


// BINARY SEARCH ve LINEAR SEARCH
int ikili_ara_plaka(Tir *a, int n, const char *plaka)
{
    int sol = 0, sag = n - 1, orta, c;
    while (sol <= sag) {
        orta = (sol + sag) / 2;
        c = metin_karsilastir(a[orta].plaka, plaka);
        if (c == 0) return orta;
        if (c < 0) sol = orta + 1; else sag = orta - 1;
    }
    return -1;
}

int ikili_ara_id(Tir *a, int n, int id)
{
    int sol = 0, sag = n - 1, orta;
    while (sol <= sag) {
        orta = (sol + sag) / 2;
        if (a[orta].id == id) return orta;
        if (a[orta].id < id) sol = orta + 1; else sag = orta - 1;
    }
    return -1;
}

/* varisa gore sirali dizide varis >= t olan ilk indis */
int ilk_varis_indisi(Tir *a, int n, int t)
{
    int sol = 0, sag = n, orta;
    while (sol < sag) {
        orta = (sol + sag) / 2;
        if (a[orta].varis < t) sol = orta + 1; else sag = orta;
    }
    return sol;
}

int dogrusal_ara_plaka(Tir *a, int n, const char *plaka)
{
    int i;
    for (i = 0; i < n; i++)
        if (metin_karsilastir(a[i].plaka, plaka) == 0) return i;
    return -1;
}

int dogrusal_ara_id(Tir *a, int n, int id)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i].id == id) return i;
    return -1;
}

/* ------------------------------------------------------------------ */
/* KNAPSACK                                                            */
/* ------------------------------------------------------------------ */
Sonuc kesirli_knapsack(Yuk *girdi, int n, int W)
{
    Sonuc s = { 0, 0, 0 };
    Yuk *a = (Yuk *)ayir((size_t)n * sizeof(Yuk));
    int i, kalan = W;
    memcpy(a, girdi, (size_t)n * sizeof(Yuk));
    merge_sort(a, n, sizeof(Yuk), kars_oran);

    for (i = 0; i < n && kalan > 0; i++) {
        if (a[i].agirlik <= kalan) {
            kalan -= a[i].agirlik;
            s.deger += a[i].deger;
        } else {                       /* son yukun bir kismi alinir */
            s.deger += (double)a[i].deger * kalan / a[i].agirlik;
            kalan = 0;
        }
        s.adet++;
    }
    s.agirlik = W - kalan;
    birak(a);
    return s;
}

Sonuc greedy_01_knapsack(Yuk *girdi, int n, int W)
{
    Sonuc s = { 0, 0, 0 };
    Yuk *a = (Yuk *)ayir((size_t)n * sizeof(Yuk));
    int i;
    memcpy(a, girdi, (size_t)n * sizeof(Yuk));
    merge_sort(a, n, sizeof(Yuk), kars_oran);

    for (i = 0; i < n; i++) {
        if (s.agirlik + a[i].agirlik <= W) {
            s.agirlik += a[i].agirlik;
            s.deger += a[i].deger;
            s.adet++;
        }
    }
    birak(a);
    return s;
}

/* 1 boyutlu DP: dp[c] = c kapasitede en buyuk deger, O(W) bellek */
Sonuc dp_knapsack_1b(Yuk *y, int n, int W)
{
    Sonuc s = { 0, 0, 0 };
    int *dp = (int *)ayir(((size_t)W + 1) * sizeof(int));
    int i, c;
    for (c = 0; c <= W; c++) dp[c] = 0;

    for (i = 0; i < n; i++)
        for (c = W; c >= y[i].agirlik; c--)          /* tersten: her yuk bir kez */
            if (dp[c - y[i].agirlik] + y[i].deger > dp[c])
                dp[c] = dp[c - y[i].agirlik] + y[i].deger;

    s.deger = dp[W];
    birak(dp);
    return s;
}

/* 2 boyutlu DP: T[i][c], O(n*W) bellek, secilen yukler geri izlenir.
   Tablo siniri asarsa calistirilmaz, *calisti = 0 olur. */
Sonuc dp_knapsack_2b(Yuk *y, int n, int W, int *calisti)
{
    Sonuc s = { 0, 0, 0 };
    int sutun = W + 1, i, c;
    int *T;

    *calisti = 0;
    if ((double)(n + 1) * sutun * sizeof(int) > DP2B_SINIR) return s;
    T = (int *)ayir_dene((size_t)(n + 1) * sutun * sizeof(int));
    if (T == NULL) return s;

    for (c = 0; c <= W; c++) T[c] = 0;
    for (i = 1; i <= n; i++) {
        int w = y[i - 1].agirlik, v = y[i - 1].deger;
        int *onceki = T + (size_t)(i - 1) * sutun, *simdi = T + (size_t)i * sutun;
        for (c = 0; c <= W; c++) {
            simdi[c] = onceki[c];
            if (c >= w && onceki[c - w] + v > simdi[c]) simdi[c] = onceki[c - w] + v;
        }
    }
    s.deger = T[(size_t)n * sutun + W];

    c = W;                                         /* geri izleme */
    for (i = n; i >= 1; i--) {
        if (T[(size_t)i * sutun + c] != T[(size_t)(i - 1) * sutun + c]) {
            s.adet++;
            s.agirlik += y[i - 1].agirlik;
            c -= y[i - 1].agirlik;
        }
    }
    birak(T);
    *calisti = 1;
    return s;
}

/* Kaba kuvvet: tum alt kumeler denenir, O(2^n * n). Kesin optimumu verir
   ama ustel oldugu icin sadece kucuk n (<= 24) ile kullanilir. */
Sonuc kaba_kuvvet_knapsack(Yuk *y, int n, int W)
{
    Sonuc s = { 0, 0, 0 };
    long maske, agirlik, limit = 1L << n;
    double deger;
    int i;
    for (maske = 0; maske < limit; maske++) {
        agirlik = 0; deger = 0;
        for (i = 0; i < n; i++)
            if (maske & (1L << i)) { agirlik += y[i].agirlik; deger += y[i].deger; }
        if (agirlik <= W && deger > s.deger) { s.deger = deger; s.agirlik = (int)agirlik; }
    }
    return s;
}


/* PERON PLANLAMA: Activity Selection ve Weighted Interval DP          */
Aralik *araliklari_olustur(Tir *t, int n)
{
    Aralik *a = (Aralik *)ayir((size_t)n * sizeof(Aralik));
    int i;
    for (i = 0; i < n; i++) {
        a[i].id = t[i].id;
        a[i].bas = t[i].peron_bas;
        a[i].bit = t[i].peron_bit;
        a[i].agirlik = t[i].oncelik;
    }
    return a;
}

/* en erken biten isi sec */
Sonuc activity_selection(Aralik *girdi, int n)
{
    Sonuc s = { 0, 0, 0 };
    Aralik *a = (Aralik *)ayir((size_t)n * sizeof(Aralik));
    int i, son_bitis = -1;
    memcpy(a, girdi, (size_t)n * sizeof(Aralik));
    merge_sort(a, n, sizeof(Aralik), kars_bitis);

    for (i = 0; i < n; i++) {
        if (a[i].bas >= son_bitis) {
            son_bitis = a[i].bit;
            s.adet++;
            s.deger += a[i].agirlik;
        }
    }
    birak(a);
    return s;
}

Sonuc agirlikli_aralik_dp(Aralik *girdi, int n)
{
    Sonuc s = { 0, 0, 0 };
    Aralik *a = (Aralik *)ayir((size_t)n * sizeof(Aralik));
    int *p = (int *)ayir((size_t)n * sizeof(int));
    long long *M = (long long *)ayir(((size_t)n + 1) * sizeof(long long));
    int j, sol, sag, orta;

    memcpy(a, girdi, (size_t)n * sizeof(Aralik));
    merge_sort(a, n, sizeof(Aralik), kars_bitis);

    for (j = 0; j < n; j++) {            /* p[j]: bitisi a[j].bas'tan kucuk/esit olan is sayisi */
        sol = 0; sag = j;
        while (sol < sag) {
            orta = (sol + sag) / 2;
            if (a[orta].bit <= a[j].bas) sol = orta + 1; else sag = orta;
        }
        p[j] = sol;
    }

    M[0] = 0;
    for (j = 1; j <= n; j++) {
        long long al = a[j - 1].agirlik + M[p[j - 1]];
        M[j] = (al > M[j - 1]) ? al : M[j - 1];
    }
    s.deger = (double)M[n];

    j = n;                                /* secilen is sayisi icin geri izleme */
    while (j > 0) {
        if (a[j - 1].agirlik + M[p[j - 1]] > M[j - 1]) { s.adet++; j = p[j - 1]; }
        else j--;
    }
    birak(M); birak(p); birak(a);
    return s;
}

// DOSYADAN VERI OKUMA
int satir_say(const char *dosya){
    FILE *f = fopen(dosya, "r");
    char satir[256];
    int n = 0;
    if (f == NULL) return 0;
    while (fgets(satir, sizeof satir, f)) n++;
    fclose(f);
    return n - 1;                         /* baslik satiri haric */
}

int veri_oku(int N, Tir **t, int *nt, Yuk **y, int *ny)
{
    char ad1[64], ad2[64], satir[256];
    FILE *f;
    int i;

    sprintf(ad1, "tirlar_%d.csv", N);
    sprintf(ad2, "yukler_%d.csv", N);
    *nt = satir_say(ad1);
    *ny = satir_say(ad2);
    if (*nt <= 0 || *ny <= 0) return 0;

    *t = (Tir *)ayir((size_t)*nt * sizeof(Tir));
    *y = (Yuk *)ayir((size_t)*ny * sizeof(Yuk));

    f = fopen(ad1, "r");
    if (fgets(satir, sizeof satir, f) == NULL) { fclose(f); return 0; }
    for (i = 0; i < *nt && fgets(satir, sizeof satir, f); i++) {
        Tir *r = &(*t)[i];
        sscanf(satir, "%d;%15[^;];%d;%d;%d;%d;%d;%d", &r->id, r->plaka, &r->varis, &r->oncelik,
               &r->islem, &r->maliyet, &r->peron_bas, &r->peron_bit);
    }
    fclose(f);

    f = fopen(ad2, "r");
    if (fgets(satir, sizeof satir, f) == NULL) { fclose(f); return 0; }
    for (i = 0; i < *ny && fgets(satir, sizeof satir, f); i++)
        sscanf(satir, "%d;%d;%d", &(*y)[i].id, &(*y)[i].agirlik, &(*y)[i].deger);
    fclose(f);
    return 1;
}

//ÇIKTI RAPORU
char *cikti = NULL;
size_t cikti_uz = 0, cikti_kap = 0;

void cikti_temizle(void)
{
    cikti_uz = 0;
    if (cikti) cikti[0] = '\0';
}

void cikti_ekle(const char *s)
{
    size_t n = strlen(s);
    if (cikti_uz + 2 * n + 1 > cikti_kap) {
        cikti_kap = (cikti_uz + 2 * n + 1) * 2 + 4096;
        cikti = (char *)realloc(cikti, cikti_kap);
        if (cikti == NULL) exit(1);
    }
    for (; *s; s++) {
#ifdef _WIN32
        if (*s == '\n') cikti[cikti_uz++] = '\r';
#endif
        cikti[cikti_uz++] = *s;
    }
    cikti[cikti_uz] = '\0';
}

void yaz(const char *bicim, ...)
{
    char gecici[2048];
    va_list ap;
    va_start(ap, bicim);
    vsprintf(gecici, bicim, ap);
    va_end(ap);
    cikti_ekle(gecici);
}

// UTF-8 metinde harf sayısı
int harf_say(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

void bosluk(int n) { while (n-- > 0) cikti_ekle(" "); }
void sola(const char *s, int gen)  { cikti_ekle(s); bosluk(gen - harf_say(s)); }
void saga(const char *s, int gen)  { bosluk(gen - harf_say(s)); cikti_ekle(s); }
void cizgi(int n) { while (n-- > 0) cikti_ekle("─"); cikti_ekle("\n"); }

void tir_listele(Tir *a, int n, int adet)
{
    int i;
    cikti_ekle("  ");
    sola("ID", 8); sola("Plaka", 14); sola("Varış", 8); sola("Öncelik", 9);
    sola("İşlem", 7); sola("TL/dk", 7); cikti_ekle("Peron (dk)\n");
    for (i = 0; i < n && i < adet; i++)
        yaz("  %-8d%-14s%-8d%-9d%-7d%-7d%d-%d\n", a[i].id, a[i].plaka, a[i].varis,
            a[i].oncelik, a[i].islem, a[i].maliyet, a[i].peron_bas, a[i].peron_bit);
    if (n > adet) yaz("  ... (%d kayıt daha)\n", n - adet);
}

// İŞLEMLER:
int veri_yukle(int N)
{
    Tir *t; Yuk *y; int nt, ny;
    if (!veri_oku(N, &t, &nt, &y, &ny)) return 0;
    birak(tirlar); birak(yukler);
    tirlar = t; yukler = y; tir_sayisi = nt; yuk_sayisi = ny;
    return 1;
}

void islem_yukle(int N)
{
    cikti_temizle();
    if (!veri_yukle(N)) {
        yaz("Dosya bulunamadı: tirlar_%d.csv / yukler_%d.csv\n", N, N);
        yaz("CSV dosyalarını programla aynı klasöre koyun.\n");
        return;
    }
    yaz("VERİ SETİ YÜKLENDİ\n");
    cizgi(60);
    yaz("Dosyalar   : tirlar_%d.csv, yukler_%d.csv\n", N, N);
    yaz("Tır sayısı : %d\nYük sayısı : %d\n\n", tir_sayisi, yuk_sayisi);
    tir_listele(tirlar, tir_sayisi, 15);
}

void islem_listele(int adet)
{
    int i;
    cikti_temizle();
    yaz("TIR KAYITLARI (dosyadaki sırayla, ilk %d / %d)\n", adet < tir_sayisi ? adet : tir_sayisi, tir_sayisi);
    cizgi(72);
    tir_listele(tirlar, tir_sayisi, adet);

    yaz("\nYÜKLER (ilk %d / %d)\n", adet < yuk_sayisi ? adet : yuk_sayisi, yuk_sayisi);
    cizgi(50);
    cikti_ekle("  "); sola("ID", 8); sola("Ağırlık", 12); sola("Değer", 10); cikti_ekle("Değer/10 kg\n");
    for (i = 0; i < yuk_sayisi && i < adet; i++)
        yaz("  %-8d%6d kg   %-10d%.2f\n", yukler[i].id, yukler[i].agirlik * 10, yukler[i].deger,
            (double)yukler[i].deger / yukler[i].agirlik);
}

const char *SIRA_ADI[4] = { "varış zamanı (artan)", "öncelik puanı (azalan)", "ID (artan)", "plaka (alfabetik)" };

void islem_sirala(int anahtar)
{
    Karsilastir k[4] = { kars_varis, kars_oncelik, kars_id, kars_plaka };
    double t;
    int i, sirali = 1;

    cikti_temizle();
    bellek_tepe = bellek_su_an;
    t = zaman();
    merge_sort(tirlar, tir_sayisi, sizeof(Tir), k[anahtar]);
    t = zaman() - t;
    for (i = 1; i < tir_sayisi; i++)
        if (k[anahtar](&tirlar[i - 1], &tirlar[i]) > 0) sirali = 0;

    yaz("MERGE SORT – %s\n", SIRA_ADI[anahtar]);
    cizgi(60);
    yaz("Sıralanan kayıt : %d\n", tir_sayisi);
    yaz("Süre            : %.3f ms\n", t * 1000);
    yaz("Ek bellek       : %.1f KB  (birleştirme için geçici dizi, O(n))\n",
        (bellek_tepe - bellek_su_an) / 1024.0);
    yaz("Kontrol         : %s\n\n", sirali ? "dizi sıralı" : "HATA: dizi sıralı değil");
    yaz("İlk 20 kayıt:\n");
    tir_listele(tirlar, tir_sayisi, 20);
}

/* Tek bir aramanın süresi çok kısa olduğu için arama R kez tekrarlanıp
   ortalaması alınır. volatile: derleyici döngüyü silmesin diye. */
void arama_sureleri_yaz(double ikili_ns, double dogrusal_ns, int dogrusal_konum)
{
    yaz("\nBinary Search (sorgu başına) : %10.1f ns   O(log n)\n", ikili_ns);
    yaz("Linear Search (sorgu başına) : %10.1f ns   O(n)\n", dogrusal_ns);
    if (dogrusal_konum >= 0)
        yaz("Linear Search kaydı dizinin %d. sırasında buldu (%d kayda baktı).\n",
            dogrusal_konum + 1, dogrusal_konum + 1);
    else
        yaz("Kayıt olmadığı için Linear Search %d kaydın hepsine baktı.\n", tir_sayisi);
    if (ikili_ns > 0 && dogrusal_ns > ikili_ns)
        yaz("Binary Search %.1f kat daha hızlı.\n", dogrusal_ns / ikili_ns);
    else
        yaz("Kayıt dizinin başında olduğu için Linear Search daha hızlı buldu;\n"
            "dizinin sonundaki bir kayıtla veya olmayan bir kayıtla deneyin.\n");
}

void islem_ara_id(int aranan)
{
    Tir *kopya = (Tir *)ayir((size_t)tir_sayisi * sizeof(Tir));
    volatile int id = aranan, sonuc = -1, s2;
    double t1, t2;
    int r, n = tir_sayisi;

    cikti_temizle();
    memcpy(kopya, tirlar, (size_t)n * sizeof(Tir));
    merge_sort(kopya, n, sizeof(Tir), kars_id);
    t1 = zaman(); for (r = 0; r < 10000; r++) sonuc = ikili_ara_id(kopya, n, id);  t1 = zaman() - t1;
    t2 = zaman(); for (r = 0; r < 100; r++)   s2 = dogrusal_ara_id(tirlar, n, id);  t2 = zaman() - t2;

    yaz("BINARY SEARCH – ID ile arama: %d\n", aranan);
    cizgi(60);
    if (sonuc >= 0) { yaz("BULUNDU:\n\n"); tir_listele(&kopya[sonuc], 1, 1); }
    else yaz("Bu ID'ye sahip tır yok.\n");
    arama_sureleri_yaz(t1 / 10000 * 1e9, t2 / 100 * 1e9, s2);
    (void)s2;
    birak(kopya);
}

void islem_ara_plaka(const char *girilen)
{
    Tir *kopya = (Tir *)ayir((size_t)tir_sayisi * sizeof(Tir));
    char plaka[32];
    volatile int sonuc = -1, s2;
    double t1, t2;
    int r, i, n = tir_sayisi;

    cikti_temizle();
    strncpy(plaka, girilen, 31); plaka[31] = '\0';
    for (i = 0; plaka[i]; i++) if (plaka[i] >= 'a' && plaka[i] <= 'z') plaka[i] -= 32;   /* büyük harfe çevir */

    memcpy(kopya, tirlar, (size_t)n * sizeof(Tir));
    merge_sort(kopya, n, sizeof(Tir), kars_plaka);
    t1 = zaman(); for (r = 0; r < 10000; r++) sonuc = ikili_ara_plaka(kopya, n, plaka); t1 = zaman() - t1;
    t2 = zaman(); for (r = 0; r < 100; r++)   s2 = dogrusal_ara_plaka(tirlar, n, plaka); t2 = zaman() - t2;

    yaz("BINARY SEARCH – Plaka ile arama: \"%s\"\n", plaka);
    cizgi(60);
    if (sonuc >= 0) { yaz("BULUNDU:\n\n"); tir_listele(&kopya[sonuc], 1, 1); }
    else yaz("Bu plakaya sahip tır yok. (Biçim: 34 ABC 123)\n");
    arama_sureleri_yaz(t1 / 10000 * 1e9, t2 / 100 * 1e9, s2);
    (void)s2;
    birak(kopya);
}

void islem_ara_aralik(int bas, int bit)
{
    Tir *kopya = (Tir *)ayir((size_t)tir_sayisi * sizeof(Tir));
    int a, b, n = tir_sayisi;

    cikti_temizle();
    memcpy(kopya, tirlar, (size_t)n * sizeof(Tir));
    merge_sort(kopya, n, sizeof(Tir), kars_varis);
    a = ilk_varis_indisi(kopya, n, bas);      /* varışı >= bas olan ilk tır */
    b = ilk_varis_indisi(kopya, n, bit);      /* varışı >= bit olan ilk tır */

    yaz("BINARY SEARCH – Varış aralığı [%d, %d) dakika\n", bas, bit);
    cizgi(60);
    yaz("Bu aralıkta gelen tır sayısı: %d\n", b - a);
    yaz("(İki binary search: ilk indis %d, son indis %d; fark = tır sayısı)\n\n", a, b);
    if (b > a) tir_listele(&kopya[a], b - a, 30);
    birak(kopya);
}

void islem_yuk(int ton)
{
    int W = ton * 100, calisti, i;
    Sonuc s[4];
    double ms[4], kb[4], t;
    const char *ad[4] = { "Fractional (Greedy)", "Greedy 0/1", "DP 0/1 – 1B tablo", "DP 0/1 – 2B tablo" };
    char tmp[64];

    cikti_temizle();
    for (i = 0; i < 4; i++) {
        bellek_tepe = bellek_su_an;
        t = zaman();
        if (i == 0) s[i] = kesirli_knapsack(yukler, yuk_sayisi, W);
        if (i == 1) s[i] = greedy_01_knapsack(yukler, yuk_sayisi, W);
        if (i == 2) s[i] = dp_knapsack_1b(yukler, yuk_sayisi, W);
        if (i == 3) s[i] = dp_knapsack_2b(yukler, yuk_sayisi, W, &calisti);
        ms[i] = (zaman() - t) * 1000;
        kb[i] = (bellek_tepe - bellek_su_an) / 1024.0;
    }

    yaz("YÜK SEÇİMİ (KNAPSACK) – %d yük, kapasite %d ton (W = %d birim)\n", yuk_sayisi, ton, W);
    cizgi(80);
    sola("Yöntem", 24); saga("Değer", 12); saga("DP'ye %", 10); saga("Süre (ms)", 12); saga("Bellek (KB)", 14);
    cikti_ekle("\n");
    cizgi(80);
    for (i = 0; i < 4; i++) {
        sola(ad[i], 24);
        if (i == 3 && !calisti) { cikti_ekle("  bellek sınırı aşıldı, çalıştırılmadı\n"); continue; }
        sprintf(tmp, "%.1f", s[i].deger);                       saga(tmp, 12);
        sprintf(tmp, "%.2f", 100 * s[i].deger / s[2].deger);    saga(tmp, 10);
        sprintf(tmp, "%.3f", ms[i]);                            saga(tmp, 12);
        sprintf(tmp, "%.1f", kb[i]);                            saga(tmp, 14);
        cikti_ekle("\n");
    }
    cizgi(80);
    if (calisti) yaz("DP'nin seçtiği yük    : %d adet, %.2f ton\n", s[3].adet, s[3].agirlik / 100.0);
    yaz("Greedy 0/1'in seçtiği : %d adet, %.2f ton\n\n", s[1].adet, s[1].agirlik / 100.0);
    yaz("• Fractional, yükler bölünebilseydi alınacak değerdir; 0/1 için üst sınırdır.\n");
    yaz("• Greedy 0/1 / DP oranı: %%%.2f (Greedy'nin optimumdan kaybı: %%%.2f)\n",
        100 * s[1].deger / s[2].deger, 100 * (s[2].deger - s[1].deger) / s[2].deger);
    yaz("• DP-2B tablosu %.0f KB, DP-1B dizisi %.1f KB yer tuttu.\n",
        (double)(yuk_sayisi + 1) * (W + 1) * sizeof(int) / 1024, (W + 1) * sizeof(int) / 1024.0);
}

void islem_peron(void)
{
    Aralik *a = araliklari_olustur(tirlar, tir_sayisi);
    Sonuc g, d;
    double t1, t2;
    char tmp[64];

    cikti_temizle();
    t1 = zaman(); g = activity_selection(a, tir_sayisi);   t1 = zaman() - t1;
    t2 = zaman(); d = agirlikli_aralik_dp(a, tir_sayisi);  t2 = zaman() - t2;

    yaz("PERON PLANLAMA – %d tırın rampa talebi, tek rampa\n", tir_sayisi);
    cizgi(72);
    sola("Yöntem", 30); saga("İş sayısı", 11); saga("Toplam öncelik", 16); saga("Süre (ms)", 12);
    cikti_ekle("\n");
    cizgi(72);
    sola("Activity Selection (Greedy)", 30);
    sprintf(tmp, "%d", g.adet); saga(tmp, 11); sprintf(tmp, "%.0f", g.deger); saga(tmp, 16);
    sprintf(tmp, "%.3f", t1 * 1000); saga(tmp, 12); cikti_ekle("\n");
    sola("Weighted Interval (DP)", 30);
    sprintf(tmp, "%d", d.adet); saga(tmp, 11); sprintf(tmp, "%.0f", d.deger); saga(tmp, 16);
    sprintf(tmp, "%.3f", t2 * 1000); saga(tmp, 12); cikti_ekle("\n");
    cizgi(72);
    yaz("• Greedy en çok tırı yanaştırır ama öncelik puanlarına bakmaz.\n");
    yaz("• DP toplam önceliği en büyük yapar.\n");
    yaz("• Greedy / DP oranı: %%%.2f (toplam öncelikte kayıp: %%%.2f)\n",
        100 * g.deger / d.deger, 100 * (d.deger - g.deger) / d.deger);
    birak(a);
}

// DENEY: 5 veri setinde tüm algoritmaların süre / bellek / kalitesi
#define ALG_SAYISI 9
const char *ALG_AD[ALG_SAYISI] = {
    "Merge Sort", "Binary Search x2000", "Linear Search x2000", "Fractional Knapsack",
    "Greedy 0/1 Knapsack", "DP Knapsack (1B)", "DP Knapsack (2B)", "Activity Selection",
    "Weighted Interval DP"
};
const char *ALG_ZAMAN[ALG_SAYISI] = {
    "O(n log n)", "O(Q log n)", "O(Q n)", "O(n log n)", "O(n log n)", "O(n W)", "O(n W)", "O(n log n)", "O(n log n)"
};
const char *ALG_BELLEK[ALG_SAYISI] = { "O(n)", "O(1)", "O(1)", "O(n)", "O(n)", "O(W)", "O(n W)", "O(n)", "O(n)" };

/* deneyde kullanılan ortak veriler */
Tir *d_tir, *d_kopya, *d_plaka_sirali;
Yuk *d_yuk;
Aralik *d_aralik;
char d_sorgu[SORGU_SAYISI][16];
int d_n, d_W, d_calisti;
volatile int d_bulunan;
Sonuc d_sonuc;

void hazirla_kopya(void) { memcpy(d_kopya, d_tir, (size_t)d_n * sizeof(Tir)); }
void calistir_merge(void) { merge_sort(d_kopya, d_n, sizeof(Tir), kars_varis); }
void calistir_ikili(void) { int q; for (q = 0; q < SORGU_SAYISI; q++) d_bulunan += ikili_ara_plaka(d_plaka_sirali, d_n, d_sorgu[q]); }
void calistir_dogrusal(void) { int q; for (q = 0; q < SORGU_SAYISI; q++) d_bulunan += dogrusal_ara_plaka(d_tir, d_n, d_sorgu[q]); }
void calistir_kesirli(void) { d_sonuc = kesirli_knapsack(d_yuk, d_n, d_W); }
void calistir_greedy01(void) { d_sonuc = greedy_01_knapsack(d_yuk, d_n, d_W); }
void calistir_dp1(void) { d_sonuc = dp_knapsack_1b(d_yuk, d_n, d_W); }
void calistir_kaba(void) { d_sonuc = kaba_kuvvet_knapsack(d_yuk, d_n, d_W); }
void calistir_dp2(void) { d_sonuc = dp_knapsack_2b(d_yuk, d_n, d_W, &d_calisti); }
void calistir_activity(void) { d_sonuc = activity_selection(d_aralik, d_n); }
void calistir_wis(void) { d_sonuc = agirlikli_aralik_dp(d_aralik, d_n); }

/* Küçük n'de süre çok kısa olduğu için en az 0.2 sn dolana kadar tekrar
   edilip ortalama alınır. hazirla() süresi ölçüme katılmaz. */
void olc(void (*hazirla)(void), void (*calistir)(void), double *ms, double *kb)
{
    double toplam = 0, t;
    size_t ek = 0;
    int tekrar = 0;
    while ((toplam < 0.2 || tekrar < 3) && toplam < 1.5) {
        if (hazirla) hazirla();
        bellek_tepe = bellek_su_an;
        t = zaman();
        calistir();
        toplam += zaman() - t;
        tekrar++;
        if (bellek_tepe - bellek_su_an > ek) ek = bellek_tepe - bellek_su_an;
    }
    *ms = toplam / tekrar * 1000;
    *kb = ek / 1024.0;
}

/* ilerleme: deney sürerken durum satırına mesaj yazan fonksiyon (NULL olabilir) */
void islem_deney(int ton, void (*ilerleme)(const char *))
{
    double ms[ALG_SAYISI][BOYUT_SAYISI], kb[ALG_SAYISI][BOYUT_SAYISI];
    double kesirli[BOYUT_SAYISI], greedy[BOYUT_SAYISI], dp[BOYUT_SAYISI];
    double act[BOYUT_SAYISI], wis[BOYUT_SAYISI], dp2[BOYUT_SAYISI];
    int calisti2b[BOYUT_SAYISI], dogru[BOYUT_SAYISI][4];
    int KUCUK_N[5] = { 8, 12, 16, 20, 24 }, kucuk_W[5];
    double kk_ms[5], kd_ms[5], kk_deger[5], kd_deger[5], kg_deger[5], gecici, t0 = zaman();
    int b, a, q, ny;
    char mesaj[128], tmp[64];
    FILE *f;

    cikti_temizle();
    d_W = ton * 100;
    for (b = 0; b < BOYUT_SAYISI; b++) {
        if (!veri_oku(BOYUTLAR[b], &d_tir, &d_n, &d_yuk, &ny)) {
            yaz("tirlar_%d.csv / yukler_%d.csv bulunamadı!\n", BOYUTLAR[b], BOYUTLAR[b]);
            return;
        }
        sprintf(mesaj, "Deney sürüyor: n = %d ölçülüyor (%d/5)...", d_n, b + 1);
        if (ilerleme) ilerleme(mesaj);

        d_kopya = (Tir *)ayir((size_t)d_n * sizeof(Tir));
        d_plaka_sirali = (Tir *)ayir((size_t)d_n * sizeof(Tir));
        memcpy(d_plaka_sirali, d_tir, (size_t)d_n * sizeof(Tir));
        merge_sort(d_plaka_sirali, d_n, sizeof(Tir), kars_plaka);
        for (q = 0; q < SORGU_SAYISI; q++) {       /* yarısı var olan, yarısı olmayan plaka */
            if (q % 2 == 0) strcpy(d_sorgu[q], d_tir[(q * 7919) % d_n].plaka);
            else sprintf(d_sorgu[q], "00 X %d", q);
        }
        d_aralik = araliklari_olustur(d_tir, d_n);

        olc(hazirla_kopya, calistir_merge, &ms[0][b], &kb[0][b]);
        olc(NULL, calistir_ikili,     &ms[1][b], &kb[1][b]);
        olc(NULL, calistir_dogrusal,  &ms[2][b], &kb[2][b]);
        olc(NULL, calistir_kesirli,   &ms[3][b], &kb[3][b]); kesirli[b] = d_sonuc.deger;
        olc(NULL, calistir_greedy01,  &ms[4][b], &kb[4][b]); greedy[b] = d_sonuc.deger;
        olc(NULL, calistir_dp1,       &ms[5][b], &kb[5][b]); dp[b] = d_sonuc.deger;
        olc(NULL, calistir_dp2,       &ms[6][b], &kb[6][b]); calisti2b[b] = d_calisti; dp2[b] = d_sonuc.deger;
        if (!d_calisti) kb[6][b] = (double)(d_n + 1) * (d_W + 1) * sizeof(int) / 1024;
        olc(NULL, calistir_activity,  &ms[7][b], &kb[7][b]); act[b] = d_sonuc.deger;
        olc(NULL, calistir_wis,       &ms[8][b], &kb[8][b]); wis[b] = d_sonuc.deger;

        /* doğruluk kontrolleri */
        hazirla_kopya(); calistir_merge();
        dogru[b][0] = 1;
        for (q = 1; q < d_n; q++) if (d_kopya[q - 1].varis > d_kopya[q].varis) dogru[b][0] = 0;
        dogru[b][1] = 1;
        for (q = 0; q < SORGU_SAYISI; q++)
            if ((ikili_ara_plaka(d_plaka_sirali, d_n, d_sorgu[q]) >= 0) != (dogrusal_ara_plaka(d_tir, d_n, d_sorgu[q]) >= 0))
                dogru[b][1] = 0;
        dogru[b][2] = !calisti2b[b] || dp2[b] == dp[b];
        dogru[b][3] = kesirli[b] >= dp[b] && dp[b] >= greedy[b] && wis[b] >= act[b];

        /* küçük örneklerde üstel kaba kuvvet ile karşılaştırma (100'lük veriden) */
        if (b == 0) {
            int k, i, n_eski = d_n, W_eski = d_W;
            if (ilerleme) ilerleme("Deney sürüyor: kaba kuvvet karşılaştırması (n = 8 ... 24)...");
            for (k = 0; k < 5; k++) {
                d_n = KUCUK_N[k];
                d_W = 0;
                for (i = 0; i < d_n; i++) d_W += d_yuk[i].agirlik;
                d_W /= 2;                        /* yüklerin yarısı sığacak kapasite */
                kucuk_W[k] = d_W;
                olc(NULL, calistir_kaba, &kk_ms[k], &gecici);   kk_deger[k] = d_sonuc.deger;
                olc(NULL, calistir_dp1, &kd_ms[k], &gecici);    kd_deger[k] = d_sonuc.deger;
                kg_deger[k] = greedy_01_knapsack(d_yuk, d_n, d_W).deger;
            }
            d_n = n_eski; d_W = W_eski;
        }
        birak(d_aralik); birak(d_plaka_sirali); birak(d_kopya); birak(d_tir); birak(d_yuk);
    }

    yaz("DENEY SONUÇLARI – kapasite %d ton, toplam süre %.1f sn\n\n", ton, zaman() - t0);

    yaz("TABLO 1 – Ortalama çalışma süresi (ms)\n");
    cizgi(110);
    sola("Algoritma", 22); sola("Zaman", 12); sola("Bellek", 8);
    for (b = 0; b < BOYUT_SAYISI; b++) yaz("%13d", BOYUTLAR[b]);
    cikti_ekle("\n");
    cizgi(110);
    for (a = 0; a < ALG_SAYISI; a++) {
        yaz("%-22s%-12s%-8s", ALG_AD[a], ALG_ZAMAN[a], ALG_BELLEK[a]);
        for (b = 0; b < BOYUT_SAYISI; b++) {
            if (a == 6 && !calisti2b[b]) yaz("%13s", "-");
            else yaz("%13.4f", ms[a][b]);
        }
        cikti_ekle("\n");
    }

    yaz("\nTABLO 2 – Ek bellek (KB)   (parantez: çalıştırılsaydı gerekecek tablo)\n");
    cizgi(90);
    sola("Algoritma", 22);
    for (b = 0; b < BOYUT_SAYISI; b++) yaz("%13d", BOYUTLAR[b]);
    cikti_ekle("\n");
    cizgi(90);
    for (a = 0; a < ALG_SAYISI; a++) {
        yaz("%-22s", ALG_AD[a]);
        for (b = 0; b < BOYUT_SAYISI; b++) {
            if (a == 6 && !calisti2b[b]) { sprintf(tmp, "(%.0f)", kb[a][b]); yaz("%13s", tmp); }
            else yaz("%13.1f", kb[a][b]);
        }
        cikti_ekle("\n");
    }

    yaz("\nTABLO 3 – Çözüm kalitesi\n");
    cizgi(104);
    sola("n", 8); saga("Fractional", 12); saga("DP", 10); saga("Greedy01", 10); saga("Greedy/DP %", 13);
    cikti_ekle(" |"); saga("Activity", 11); saga("WIS DP", 10); saga("Activity/DP %", 15);
    cikti_ekle("\n");
    cizgi(104);
    for (b = 0; b < BOYUT_SAYISI; b++)
        yaz("%-8d%12.1f%10.0f%10.0f%13.3f |%11.0f%10.0f%15.3f\n", BOYUTLAR[b], kesirli[b], dp[b],
            greedy[b], 100 * greedy[b] / dp[b], act[b], wis[b], 100 * act[b] / wis[b]);

    yaz("\nTABLO 4 – Doğruluk kontrolleri\n");
    cizgi(84);
    sola("n", 8); saga("Sort sıralı", 14); saga("Binary=Linear", 16); saga("DP1B=DP2B", 12);
    saga("Fract ≥ DP ≥ Greedy", 24); cikti_ekle("\n");
    cizgi(84);
    for (b = 0; b < BOYUT_SAYISI; b++)
        yaz("%-8d%14s%16s%12s%24s\n", BOYUTLAR[b], dogru[b][0] ? "EVET" : "HAYIR",
            dogru[b][1] ? "EVET" : "HAYIR", dogru[b][2] ? "EVET" : "HAYIR", dogru[b][3] ? "EVET" : "HAYIR");

    yaz("\nTABLO 5 – Küçük örneklerde kaba kuvvet O(2^n) ile karşılaştırma\n");
    cizgi(100);
    sola("n", 5); saga("W", 7); saga("Kaba kuvvet (ms)", 18); saga("DP (ms)", 12); saga("Optimum", 10);
    saga("DP", 10); saga("Greedy", 10); saga("Greedy kayıp %", 16); cikti_ekle("\n");
    cizgi(100);
    for (a = 0; a < 5; a++)
        yaz("%-5d%7d%18.4f%12.4f%10.0f%10.0f%10.0f%16.3f\n", KUCUK_N[a], kucuk_W[a], kk_ms[a],
            kd_ms[a], kk_deger[a], kd_deger[a], kg_deger[a], 100 * (kk_deger[a] - kg_deger[a]) / kk_deger[a]);
    yaz("Kaba kuvvet her 4 yükte ~16 kat yavaşlar; n = 50 için 2^50 alt küme denenemez.\n");

    f = fopen("deney_sonuclari.csv", "w");
    if (f != NULL) {
        fprintf(f, "algoritma;n;sure_ms;bellek_kb\n");
        for (a = 0; a < ALG_SAYISI; a++)
            for (b = 0; b < BOYUT_SAYISI; b++)
                fprintf(f, "%s;%d;%f;%f\n", ALG_AD[a], BOYUTLAR[b], ms[a][b], kb[a][b]);
        fclose(f);
        yaz("\nSüre ve bellek ölçümleri deney_sonuclari.csv dosyasına yazıldı.\n");
    }
}

#ifdef _WIN32
/* ================================================================== */
/* WINDOWS PENCERE ARAYÜZÜ (Win32 API)                                 */
/* Sadece windows.h kullanılır, ek kütüphane gerekmez. Yazı tipleri    */
/* gdi32.dll'den çalışma anında alınır; böylece Dev-C++ / Code::Blocks */
/* ile ek bağlama (linker) ayarı yapmadan derlenir.                    */
/* ================================================================== */
enum {
    ID_VERI_SEC = 100, ID_YUKLE, ID_SIRA_SEC, ID_SIRALA, ID_LISTELE,
    ID_ARA_SEC, ID_ARA1, ID_ARA2, ID_ARA, ID_KAPASITE, ID_HESAPLA,
    ID_PERON, ID_DENEY
};
#define WM_DENEY_BITTI (WM_APP + 1)
#define SOL_GENISLIK 300

HWND h_ana, h_cikti, h_durum, h_aktif, h_veri_sec, h_sira_sec, h_ara_sec;
HWND h_ara1, h_ara2, h_ara1_etiket, h_ara2_etiket, h_kapasite;
HWND h_butonlar[8];
int buton_sayisi = 0, deney_ton = 24;
HFONT yazi_normal, yazi_kalin, yazi_sabit;

/* UTF-8 metni Windows'un kullandığı geniş (UTF-16) metne çevirir */
wchar_t *genis_metin(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = (wchar_t *)malloc(n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

void metin_yaz(HWND h, const char *s)
{
    wchar_t *w = genis_metin(s);
    SetWindowTextW(h, w);
    free(w);
}

void metin_oku(HWND h, char *tampon, int boyut)
{
    wchar_t w[128];
    GetWindowTextW(h, w, 128);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, tampon, boyut, NULL, NULL);
}

typedef COLORREF (WINAPI *SetBkColor_t)(HDC, COLORREF);

/* gdi32.dll'deki bir fonksiyonun adresini çalışma anında alır */
FARPROC gdi_fonksiyon(const char *ad)
{
    static HMODULE gdi = NULL;
    if (gdi == NULL) gdi = LoadLibraryW(L"gdi32.dll");
    return gdi ? GetProcAddress(gdi, ad) : NULL;
}

typedef HFONT (WINAPI *CreateFontW_t)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD,
                                      DWORD, DWORD, DWORD, DWORD, LPCWSTR);

HFONT yazi_tipi(int boy, int kalin, const wchar_t *ad)
{
    static CreateFontW_t olustur = NULL;
    if (olustur == NULL) {
        FARPROC p = gdi_fonksiyon("CreateFontW");
        memcpy(&olustur, &p, sizeof p);
    }
    if (olustur == NULL) return NULL;
    return olustur(-boy, 0, 0, 0, kalin ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ad);
}

HWND kontrol(const wchar_t *sinif, const char *metin, DWORD stil, int x, int y, int gen, int yuk, int id)
{
    wchar_t *w = genis_metin(metin);
    DWORD ek = (wcscmp(sinif, L"EDIT") == 0) ? WS_EX_CLIENTEDGE : 0;
    HWND h = CreateWindowExW(ek, sinif, w, WS_CHILD | WS_VISIBLE | stil, x, y, gen, yuk,
                             h_ana, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    free(w);
    SendMessageW(h, WM_SETFONT, (WPARAM)yazi_normal, TRUE);
    return h;
}

HWND buton(const char *metin, int x, int y, int gen, int id)
{
    HWND h = kontrol(L"BUTTON", metin, BS_PUSHBUTTON | WS_TABSTOP, x, y, gen, 27, id);
    h_butonlar[buton_sayisi++] = h;
    return h;
}

HWND grup(const char *baslik, int y, int yuk)
{
    HWND h = kontrol(L"BUTTON", baslik, BS_GROUPBOX, 10, y, SOL_GENISLIK - 10, yuk, 0);
    SendMessageW(h, WM_SETFONT, (WPARAM)yazi_kalin, TRUE);
    return h;
}

HWND etiket(const char *metin, int x, int y, int gen, int yuk)
{
    return kontrol(L"STATIC", metin, 0, x, y + 3, gen, yuk, 0);
}

HWND secim_kutusu(const char **secenekler, int adet, int x, int y, int gen, int id)
{
    HWND h = kontrol(L"COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, gen, 200, id);
    int i;
    for (i = 0; i < adet; i++) {
        wchar_t *w = genis_metin(secenekler[i]);
        SendMessageW(h, CB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
    SendMessageW(h, CB_SETCURSEL, 0, 0);
    return h;
}

int secili(HWND h) { return (int)SendMessageW(h, CB_GETCURSEL, 0, 0); }

void cikti_goster(void)
{
    metin_yaz(h_cikti, cikti ? cikti : "");
}

void aktif_veri_yaz(void)
{
    char s[96];
    sprintf(s, "Aktif veri: %d tır, %d yük", tir_sayisi, yuk_sayisi);
    metin_yaz(h_aktif, s);
}

void durum(const char *s) { metin_yaz(h_durum, s); }

void butonlari_ac(int acik)
{
    int i;
    for (i = 0; i < buton_sayisi; i++) EnableWindow(h_butonlar[i], acik);
}

/* Arama türü değişince giriş kutularının etiketlerini değiştirir */
void arama_turu_degisti(void)
{
    int t = secili(h_ara_sec);
    if (t == 0) {                        /* plaka */
        metin_yaz(h_ara1_etiket, "Plaka:");
        if (tir_sayisi > 0) metin_yaz(h_ara1, tirlar[tir_sayisi - 1].plaka);   /* son kayıt: Linear en uzun yolu gider */
    } else if (t == 1) {                 /* ID */
        metin_yaz(h_ara1_etiket, "Tır ID:");
        metin_yaz(h_ara1, "50");
    } else {                             /* zaman aralığı */
        metin_yaz(h_ara1_etiket, "Başlangıç (dk):");
        metin_yaz(h_ara1, "100");
        metin_yaz(h_ara2, "200");
    }
    ShowWindow(h_ara2, t == 2 ? SW_SHOW : SW_HIDE);
    ShowWindow(h_ara2_etiket, t == 2 ? SW_SHOW : SW_HIDE);
}

/* Metin kutusundaki sayıyı okur; geçersizse -1 döner */
int sayi_al(HWND h, int en_az, int en_cok)
{
    char s[64], *son;
    long x;
    metin_oku(h, s, sizeof s);
    x = strtol(s, &son, 10);
    if (son == s || x < en_az || x > en_cok) return -1;
    return (int)x;
}

void kontrolleri_olustur(void)
{
    const char *veri_sec[] = { "100 kayıt", "1.000 kayıt", "5.000 kayıt", "10.000 kayıt", "50.000 kayıt" };
    const char *sira_sec[] = { "Varış zamanı", "Öncelik (azalan)", "ID", "Plaka" };
    const char *ara_sec[] = { "Plaka ile ara", "ID ile ara", "Varış zaman aralığı" };
    int x = 22, g = SOL_GENISLIK - 34;

    yazi_normal = yazi_tipi(15, 0, L"Segoe UI");
    yazi_kalin = yazi_tipi(15, 1, L"Segoe UI");
    yazi_sabit = yazi_tipi(14, 0, L"Consolas");

    grup("1) Veri seti", 8, 88);
    h_veri_sec = secim_kutusu(veri_sec, 5, x, 32, 150, ID_VERI_SEC);
    SendMessageW(h_veri_sec, CB_SETCURSEL, tir_sayisi == 100 ? 0 : 1, 0);
    buton("Yükle", x + 160, 31, g - 160, ID_YUKLE);
    h_aktif = etiket("", x, 64, g, 20);

    grup("2) Kayıtlar – Merge Sort", 104, 98);
    h_sira_sec = secim_kutusu(sira_sec, 4, x, 128, 150, ID_SIRA_SEC);
    buton("Sırala", x + 160, 127, g - 160, ID_SIRALA);
    buton("Kayıtları listele (ilk 50)", x, 162, g, ID_LISTELE);

    grup("3) Tır ara – Binary Search", 210, 150);
    h_ara_sec = secim_kutusu(ara_sec, 3, x, 234, g, ID_ARA_SEC);
    h_ara1_etiket = etiket("Plaka:", x, 268, 105, 20);
    h_ara1 = kontrol(L"EDIT", "", ES_AUTOHSCROLL | WS_TABSTOP, x + 108, 266, g - 108, 24, ID_ARA1);
    h_ara2_etiket = etiket("Bitiş (dk):", x, 298, 105, 20);
    h_ara2 = kontrol(L"EDIT", "", ES_AUTOHSCROLL | WS_TABSTOP, x + 108, 296, g - 108, 24, ID_ARA2);
    buton("Ara", x, 326, g, ID_ARA);

    grup("4) Yük seçimi – Knapsack", 368, 94);
    etiket("Kapasite (ton):", x, 394, 105, 20);
    h_kapasite = kontrol(L"EDIT", "24", ES_NUMBER | WS_TABSTOP, x + 108, 392, 60, 24, ID_KAPASITE);
    etiket("(1–100)", x + 176, 394, 60, 20);
    buton("Greedy ve DP ile hesapla", x, 426, g, ID_HESAPLA);

    grup("5) Peron planlama", 470, 64);
    buton("Planla: Activity Selection vs DP", x, 494, g, ID_PERON);

    grup("6) Deney (100 – 50.000 kayıt)", 542, 96);
    etiket("Tüm algoritmalar 5 veri setinde ölçülür\n(~15–20 sn). Kapasite 4. kutudan alınır.", x, 562, g, 36);
    buton("Deneyi başlat", x, 602, g, ID_DENEY);

    h_cikti = kontrol(L"EDIT", "", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                      WS_VSCROLL | WS_HSCROLL, SOL_GENISLIK + 10, 14, 600, 600, 0);
    SendMessageW(h_cikti, WM_SETFONT, (WPARAM)yazi_sabit, TRUE);
    SendMessageW(h_cikti, EM_SETLIMITTEXT, 0, 0);
    h_durum = kontrol(L"STATIC", "Hazır.", 0, SOL_GENISLIK + 10, 620, 600, 20, 0);

    aktif_veri_yaz();
    arama_turu_degisti();
}


void deney_ilerleme(const char *mesaj) { durum(mesaj); }

DWORD WINAPI deney_is_parcacigi(LPVOID p)
{
    (void)p;
    islem_deney(deney_ton, deney_ilerleme);
    PostMessageW(h_ana, WM_DENEY_BITTI, 0, 0);
    return 0;
}

void komut(int id)
{
    char s[64];
    int a, b;

    if (id == ID_YUKLE) {
        islem_yukle(BOYUTLAR[secili(h_veri_sec)]);
        aktif_veri_yaz();
        arama_turu_degisti();
        cikti_goster();
        durum("Veri seti yüklendi.");
        return;
    }
    if (id == ID_DENEY) {
        deney_ton = sayi_al(h_kapasite, 1, 100);
        if (deney_ton < 0) { durum("Kapasite 1 ile 100 ton arasında olmalı."); return; }
        butonlari_ac(0);
        metin_yaz(h_cikti, "Deney çalışıyor, lütfen bekleyin...");
        durum("Deney başladı...");
        CloseHandle(CreateThread(NULL, 0, deney_is_parcacigi, NULL, 0, NULL));
        return;
    }
    if (tir_sayisi == 0) {
        metin_yaz(h_cikti, "Önce bir veri seti yükleyin (1. kutu).\r\nCSV dosyaları programla aynı klasörde olmalı.");
        return;
    }
    switch (id) {
    case ID_SIRALA:  islem_sirala(secili(h_sira_sec)); durum("Merge Sort tamamlandı."); break;
    case ID_LISTELE: islem_listele(50); durum("Kayıtlar listelendi."); break;
    case ID_ARA:
        if (secili(h_ara_sec) == 0) {
            metin_oku(h_ara1, s, sizeof s);
            islem_ara_plaka(s);
        } else if (secili(h_ara_sec) == 1) {
            a = sayi_al(h_ara1, 1, 100000000);
            if (a < 0) { durum("Geçerli bir ID girin."); return; }
            islem_ara_id(a);
        } else {
            a = sayi_al(h_ara1, 0, 100000000);
            b = sayi_al(h_ara2, 0, 100000000);
            if (a < 0 || b < a) { durum("Geçerli bir aralık girin (bitiş ≥ başlangıç)."); return; }
            islem_ara_aralik(a, b);
        }
        durum("Arama tamamlandı.");
        break;
    case ID_HESAPLA:
        a = sayi_al(h_kapasite, 1, 100);
        if (a < 0) { durum("Kapasite 1 ile 100 ton arasında olmalı."); return; }
        islem_yuk(a);
        durum("Yük seçimi hesaplandı.");
        break;
    case ID_PERON: islem_peron(); durum("Peron planı hesaplandı."); break;
    default: return;
    }
    cikti_goster();
}

LRESULT CALLBACK pencere_islevi(HWND h, UINT mesaj, WPARAM wp, LPARAM lp)
{
    switch (mesaj) {
    case WM_CREATE:
        h_ana = h;
        kontrolleri_olustur();
        if (tir_sayisi > 0) { islem_yukle(tir_sayisi); cikti_goster(); }
        else metin_yaz(h_cikti, "CSV dosyaları bulunamadı.\r\ntirlar_N.csv ve yukler_N.csv dosyalarını "
                                "programla aynı klasöre koyup 1. kutudan veri seti yükleyin.");
        return 0;
    case WM_SIZE: {
        int gen = LOWORD(lp), yuk = HIWORD(lp);
        MoveWindow(h_cikti, SOL_GENISLIK + 10, 14, gen - SOL_GENISLIK - 20, yuk - 50, TRUE);
        MoveWindow(h_durum, SOL_GENISLIK + 12, yuk - 28, gen - SOL_GENISLIK - 20, 20, TRUE);
        return 0;
    }
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = 900;
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = 700;
        return 0;
    case WM_CTLCOLORSTATIC:                  /* sonuç kutusu salt okunur ama beyaz olsun */
        if ((HWND)lp == h_cikti) {
            static SetBkColor_t arka_renk = NULL;
            if (arka_renk == NULL) { FARPROC p = gdi_fonksiyon("SetBkColor"); memcpy(&arka_renk, &p, sizeof p); }
            if (arka_renk) arka_renk((HDC)wp, GetSysColor(COLOR_WINDOW));
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        }
        break;
    case WM_COMMAND:
        if (HIWORD(wp) == CBN_SELCHANGE && LOWORD(wp) == ID_ARA_SEC) arama_turu_degisti();
        else if (HIWORD(wp) == BN_CLICKED) komut(LOWORD(wp));
        return 0;
    case WM_DENEY_BITTI:
        cikti_goster();
        butonlari_ac(1);
        durum("Deney tamamlandı. Sonuçlar deney_sonuclari.csv dosyasına da yazıldı.");
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, mesaj, wp, lp);
}

/* CSV dosyaları bulunamazsa programın (.exe) bulunduğu klasöre geçip tekrar dener */
void veri_klasorunu_bul(void)
{
    wchar_t yol[MAX_PATH];
    int i;
    if (veri_yukle(1000) || veri_yukle(100)) return;
    GetModuleFileNameW(NULL, yol, MAX_PATH);
    for (i = (int)wcslen(yol) - 1; i >= 0 && yol[i] != L'\\'; i--) ;
    if (i > 0) { yol[i] = L'\0'; SetCurrentDirectoryW(yol); }
    if (!veri_yukle(1000)) veri_yukle(100);
}


void modern_gorunum(void)
{
    ACTCTXW ac;
    HANDLE h;
    ULONG_PTR cerez;
    wchar_t yol[MAX_PATH];
    GetSystemDirectoryW(yol, MAX_PATH);
    wcscat(yol, L"\\shell32.dll");
    memset(&ac, 0, sizeof ac);
    ac.cbSize = sizeof ac;
    ac.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID;
    ac.lpSource = yol;
    ac.lpResourceName = MAKEINTRESOURCEW(124);
    h = CreateActCtxW(&ac);
    if (h != INVALID_HANDLE_VALUE) ActivateActCtx(h, &cerez);
}

int main(void)
{
    WNDCLASSEXW sinif;
    MSG m;
    HWND konsol = GetConsoleWindow();
    if (konsol) ShowWindow(konsol, SW_HIDE);       /* arkadaki siyah konsol penceresini gizle */

    veri_klasorunu_bul();
    modern_gorunum();

    memset(&sinif, 0, sizeof sinif);
    sinif.cbSize = sizeof sinif;
    sinif.lpfnWndProc = pencere_islevi;
    sinif.hInstance = GetModuleHandleW(NULL);
    sinif.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    sinif.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    sinif.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    sinif.lpszClassName = L"SinirKapisiPenceresi";
    RegisterClassExW(&sinif);

    CreateWindowExW(0, L"SinirKapisiPenceresi",
                    L"Sınır Kapısı – Tır Kuyruğu ve Yükleme Optimizasyonu",
                    WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720,
                    NULL, NULL, sinif.hInstance, NULL);

    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(h_ana, &m)) {        /* Tab tuşu ile kutular arasında gezinme */
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    birak(tirlar);
    birak(yukler);
    return 0;
}

#else
/* ================================================================== */
/* WINDOWS DIŞI SİSTEMLER (Linux / macOS)                              */
/* Pencere arayüzü Windows'a özeldir. Diğer sistemlerde program tüm    */
/* işlemleri örnek değerlerle çalıştırıp sonuçları konsola yazar.      */
/* ================================================================== */
void konsol_ilerleme(const char *mesaj) { fprintf(stderr, "%s\n", mesaj); }

int main(void)
{
    if (!veri_yukle(100)) {
        printf("tirlar_100.csv / yukler_100.csv bulunamadı.\n");
        return 1;
    }
    printf("Not: Pencere arayüzü yalnızca Windows'ta açılır. Örnek çıktılar:\n\n");
    islem_sirala(0);               printf("%s\n", cikti);
    islem_ara_plaka(tirlar[tir_sayisi - 1].plaka); printf("%s\n", cikti);
    islem_ara_aralik(100, 200);    printf("%s\n", cikti);
    islem_yuk(24);                 printf("%s\n", cikti);
    islem_peron();                 printf("%s\n", cikti);
    islem_deney(24, konsol_ilerleme); printf("%s\n", cikti);
    birak(tirlar);
    birak(yukler);
    free(cikti);
    return 0;
}
#endif
