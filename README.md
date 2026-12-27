# Sınır Kapısı Tır Kuyruğu ve Yükleme Optimizasyonu

Sınır kapısında bekleyen tırların kaydını, yük seçimini ve peron planını farklı algoritmalarla çözen ve sonuçları karşılaştıran C programı. Windows'ta Win32 API ile yazılmış bir pencere arayüzü açılır; ek kütüphane gerekmez.

Gazi Üniversitesi, BMT317 Algoritmalar dersi dönem projesi.

## Problemler ve yöntemler

| Problem | Yöntemler |
|---|---|
| Tır kayıtlarını sıralama ve arama | Merge Sort, Binary Search, Linear Search |
| Kapasiteyi aşmadan en değerli yükü seçme | Fractional Knapsack, Greedy 0/1, 0/1 DP (1 ve 2 boyutlu tablo) |
| Tek peronda çakışmayan talepleri seçme | Activity Selection, Weighted Interval Scheduling (DP) |

Knapsack sonucunun doğruluğu küçük girdilerde kaba kuvvetle kontrol edilir. Sıralama ve arama için `qsort` veya `bsearch` kullanılmamıştır.

## Öne çıkan sonuçlar

Değerler `deney_sonuclari.csv` dosyasından alınmıştır.

| Karşılaştırma | Sonuç |
|---|---|
| 50.000 kayıtta 2.000 arama | Binary Search 0,25 ms, Linear Search 238,5 ms (ön sıralama hariç) |
| 10.000 yükte 0/1 DP tablosu | 2 boyutlu 93.798 KB, 1 boyutlu 9,4 KB |
| 10.000 yükte 0/1 DP süresi | 2 boyutlu 61,8 ms, 1 boyutlu 48,5 ms |

1 boyutlu tablo en iyi değeri çok az bellekle bulur, 2 boyutlu tablo ayrıca hangi yüklerin seçildiğini geri izler. 50.000 yükte 2 boyutlu tablo 256 MB sınırını aştığı için çalıştırılmaz.

## Derleme ve çalıştırma

```
gcc -O2 sinir_kapisi.c -o sinir_kapisi
```

`tirlar_N.csv` ve `yukler_N.csv` dosyaları programla aynı klasörde olmalıdır (N = 100, 1000, 5000, 10000, 50000). Linux ve macOS'ta pencere açılmaz, program örnek işlemleri konsola yazar.

## Dosyalar

- `sinir_kapisi.c`: algoritmalar, deney ve arayüz
- `tirlar_*.csv`, `yukler_*.csv`: veri setleri
- `VERI_SETLERI_OKU.txt`: sütun açıklamaları
- `deney_sonuclari.csv`: süre ve bellek ölçümleri

## Geliştiren

Kerem Aykut (iki kişilik ekip projesi)
