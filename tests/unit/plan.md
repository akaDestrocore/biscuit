# Yazılım Birimi Doğrulama Planı (UVP), sürüm 0

---

| Alan | Değer |
|---|---|
| Doküman | Yazılım Birimi Doğrulama Planı (UVP) |
| Ürün | GENX-400 |
| Standart | EN 62304:2006+A1:2015, Güvenlik sınıfı C, madde 5.5 |
| Sürüm | 0.01 |
| Hazırlayan / Gözden geçiren / Onaylayan | — / — / — |

---

## 1. Amaç ve kapsam

Bu plan, EN 62304 madde 5.5.2 (birim doğrulama süreci), 5.5.3 (birim kabul kriterleri), 5.5.4 (Sınıf C ek kriterleri) ve 5.5.5 (birim doğrulama) için mevcut Ceedling testlerinin neyi doğruladığını belgeler.

Kapsam, `Core/Src` altındaki şu birimlerdir:
- `main.c`, `nextion.c`, `core.c`, `monopolar.c`, `bipolar.c`, `touch.c`
- `plate.c`, `error.c`, `input.c`, `alarm.c`, `selftest.c`

Kapsam dışı dosyalar: `stm32f4xx_it.c` ve diğer STM32CubeMX tarafından oluşturulmuş dosyalar (bkz. EX-01, EX-02) ve `Drivers/` (EX-04). `main.c` içinde doğrulanan kısım yalnızca kullanıcı kodudur: `NEXTION_Init`, `HAL_TIM_PeriodElapsedCallback`, `main()` içindeki `USER CODE` blokları ve `Error_Handler` (`test_main.c` başlığı: "Yalnızca kullanıcı kodu test edilir"). `SystemClock_Config` ve `MX_*_Init` yalnızca hata dalları açısından çalıştırılır (EX-12).

Kurallar:
- Testler değiştirilmemiştir, kaynak kod değiştirilmemiştir.
- Kabul kriterleri mevcut testlerden çıkarılmıştır.
- Koda uymayan kriter boşluk olarak kaydedilmiştir, kriter düşürülmemiştir.

---

## 2. Referanslar

| Ref | Kaynak |
|---|---|
| R1 | EN 62304:2006+A1:2015 madde 5.5.1-5.5.5 |
| R2 | `project.yml` (Ceedling 1.2.1, Unity, CMock, gcov/gcovr) |
| R3 | `CMakeLists.txt` (hedef derleme tanımları) |
| R4 | `Core/Inc/channels_cfg.h`, `core.h`, `genx.h`, `monopolar.h`, `bipolar.h`, `nextion.h` |
| R5 | `tests/unit/test_*.c`, `tests/test/support/memory_setup.h` |

---

## 3. Doğrulama nesnesi

| Birim | Test dosyası | Not |
|---|---|---|
| `main.c` | `test_main.c` | `main` -> `appMain` yeniden adlandırılır. SOUP çağrıları makroyla stub'lara yönlendirilir. `__disable_irq()` -> `longjmp`. |
| `nextion.c` | `test_nextion.c` | Register tabanlı USART sürücüsü, durum makinesi |
| `core.c` | `test_core.c` | Çıkış sahipliği, MUX, DAC, Nextion yardımcıları |
| `monopolar.c` | `test_monopolar.c` | Mono1/Mono2 CUT/COAG |
| `bipolar.c` | `test_bipolar.c` | Bipolar CUT/COAG, autostop |
| `touch.c` | `test_touch.c` | Dokunma olayları, program yükleme |
| `plate.c` | `test_plate.c` | Plaka direnci |
| `error.c` | `test_error.c` | Hata sayfası |
| `input.c` | `test_input.c` | Pedal/kalem/hand -> Start |
| `alarm.c` | `test_alarm.c` | Ses ve alarm |
| `selftest.c` | `test_selftest.c` | Açılış testi |

---

## 4. Doğrulama yöntemi ve ortam

| Öğe | Kaynak | Değer |
|---|---|---|
| Araç | `project.yml` | Ceedling 1.2.1, Unity, CMock |
| Beyaz kutu | Test dosyaları | Her test, ilgili `.c` dosyasını doğrudan `#include` eder (statik fonksiyon ve modül değişkenleri erişilebilir). |
| Sanal çevre birimi | `memory_setup.h`, `setUp` | `virtual_mem_set_all()` ile registerlar bellekte taklit edilir. |
| Sahte nesneler | `project.yml :cmock` | `:ignore`, `:callback` eklentileri, `:enforce_strict_ordering: true`, `:fail_on_unexpected_calls: true`, `:when_ptr: :compare_data` |
| Derleme | `project.yml :flags` | `-Wall -Wextra`, `:use_test_preprocessor: :tests` |
| Kapsam | `project.yml :gcov` | gcovr, `report_include: Core/Src` |
| Ek eklentiler | `project.yml :plugins` | `sanitize`, `report_build_warnings_log`, `report_tests_log_factory` (json, html) |

**Sınırlamalar:**
- `test_main.c`, `main.c` dosyasını doğrudan `#include` eder. Mock'lar: `mock_stm32f4xx_hal.h`, `mock_stm32f4xx_hal_gpio.h`, `mock_core.h`, `mock_genx.h`, `mock_nextion.h`, `mock_monopolar.h`, `mock_bipolar.h`.
- Çağrı sırası yalnızca CMock `Expect` ile kaydedilen çağrılar için doğrulanır: `HAL_Init`, `nextion_init`, `selftest`, `monopolar_init`, `bipolar_init`, `genx_sendCmd` ve döngü fonksiyonları. `HAL_*` stub'ları (`stubHalTimPwmStart` vb.) sıraya dahil değildir.
- Stub'lar yapılandırma argümanlarını yok sayar (`(void)pCfg`). `HAL_GPIO_Init_Ignore()` kullanılır.

---

## 5. Birim kabul kriterleri (UAC)

Kriterler mevcut testlerin doğruladığı davranıştan türetilmiştir.

| ID | Kriter | Türetildiği testler (örnek) | Durum |
|---|---|---|---|
| UAC-01 | `ceedling test:all` içindeki tüm testler PASS olur. | Tüm `test_*.c` | tamamlandı |
| UAC-02 | Çağrı sırası ve sayısı sahte nesne beklentileriyle uyuşur. | `test_error_yonet_pedalError3_showsError04WithHighestPriority`, `test_touch_veriKayitOku_allSteps_readsInOrderAndReportsProgress` | tamamlandı |
| UAC-03 | Durum geçişleri ve çıkış bayrakları beklenen değerleri alır. | `test_nextion_process_*`, `test_bipolar_yonet_*`, `test_monopolar_yonet_*` | tamamlandı |
| UAC-04 | Hata yolları (zaman aşımı, kuyruk dolu, sahiplik reddi, geçersiz parametre) belirtilen dönüş kodunu verir. | `test_nextion_sendCmdBlocking_*`, `test_core_getVarRetry_*`, `test_bipolar_yonetCut_ownershipDenied_doesNotStart` | tamamlandı |
| UAC-05 | Sayısal sınır değerleri (eşik, sınır - 1, sınır+1) beklenen davranışı verir. | Bölüm 8 | çoğunlukla tamamlandı |
| UAC-06 | Hesaplanan değerler testlerdeki beklenen sabitlerle eşleşir. | `ASSERT_POL`, `TEST_ASSERT_FLOAT_WITHIN(0.001f, ...)` | tamamlandı |
| UAC-07 | Gcovr raporu `Core/Src` için üretilir. | `project.yml :gcov` | %100 test kapsamı |

---

## 6. İzlenebilirlik


### 6.1 `nextion.c`

| ID | Davranış | Doğrulayan test | Madde |
|---|---|---|---|
| N-01 | `nextion_init(NULL)` reddedilir. | `test_nextion_init_nullConfig_returnsInvalidParam` | d |
| N-02 | Init `bkcmd=3` gönderir, hata ACK'ında başarılı olana kadar tekrar eder. | `test_nextion_init_validConfig_sendsBkcmdAndReturnsOk`, `test_nextion_init_firstAckError_retriesUntilOk` | a, d, e |
| N-03 | Register yapılandırması (APB1/APB2, AFR indeksi, BRR, CR1). | `test_nextion_hwInit_apb1Usart_configuresPeripherals`, `test_nextion_hwInit_apb2Usart_enablesApb2ClockAndLowAfrPins` | e |
| N-04 | Komut kuyruğu: NULL reddi, 64 karakter kabul, 65 ret, kapasite = derinlik - 1. | `test_nextion_sendCmd_nullCmd_returnsInvalidParam`, `..._maxLenCmd_isQueued`, `..._tooLongCmd_returnsQueueFull`, `..._queueFull_returnsQueueFull` | g, h |
| N-05 | `nextion_sendNum`: pozitif/sıfır/negatif/`INT16` sınırları, buffer ve `CMD_MAX_LEN` taşma reddi. | `test_nextion_sendNum_positive_queuesPrefixAndDigits`, `..._int16Limits_writeCorrectly`, `..._prefixDoesNotFitBuffer_...`, `..._digitsDoNotFitBuffer_...`, `..._resultExceedsCmdMaxLen_...`, `..._invalidArguments_...` | g, h |
| N-06 | `nextion_sendCmdBlocking`: ACK OK, ACK hata, zaman aşımı, kuyruk dolu, NULL. | `test_nextion_sendCmdBlocking_ackOk_returnsOk`, `..._ackError_returnsError`, `..._noResponse_returnsTimeout`, `..._queueFull_...`, `..._nullCmd_...` | d |
| N-07 | Durum makinesi IDLE->SENDING->WAIT_ACK->IDLE/FAULTED/TIMEOUT, zaman aşımı sınırı. | `test_nextion_process_idleWithCommand_startsTransmission`, `..._sendingTxDoneNoAck_entersWaitAck`, `..._sendingAckOk_...`, `..._waitAckError_entersFaulted`, `..._waitAckTimeout_boundary`, `..._timeoutFaultedAndUnknownState_returnToIdle` | a, d, h |
| N-08 | TX/RX/TC ISR akışı. | `test_nextion_irqHandler_*` (9 test), `test_nextion_txFlow_commandReachesWireAndWaitsForAck` | a, b |
| N-09 | RX ayrıştırma: ACK/NUMERIC/STRING cevap deposuna, TOUCH/PAGE/EVENT/UNKNOWN frame kuyruğuna. Bölünmüş frame, taşma ve toparlanma. | `test_nextion_parseRx_ackOk_storesResponseAndSetsAckFlag`, `..._asyncFrames_goToFrameQueue`, `..._splitFrame_isProcessedWhenComplete`, `..._overflowFrame_isDiscardedAndParserRecovers`, `test_nextion_determineFrame_codeAndLengthBoundaries`, `test_nextion_isAckCode_definedCodesOnly` | b, g, h |
| N-10 | Frame kuyruğu dolunca en eski frame atılır. | `test_nextion_frameQueue_overflow_dropsOldestFrame` | c, g |
| N-11 | `nextion_getVarBlocking`: `get ` öneki, sayısal/metin cevap, buffer yetersizliği, yalnızca ACK, cevap deposu boş. | `test_nextion_getVarBlocking_*` (11 test) | b, d, g |
| N-12 | Ring bufferlar: FIFO, doluluk, sarma. | `test_nextion_rxBuff_*`, `test_nextion_txBuff_*`, `test_nextion_cmdQueue_*` | c, g |

### 6.2 `core.c`

| ID | Davranış | Doğrulayan test | Madde |
|---|---|---|---|
| C-01 | `genx_dacUygula`: 0-255 sınırlama, ceil, NaN/INF. | `test_core_dacUygula_*` (6 test) | h |
| C-02 | Kanal kaydı: NULL reddi, sıranın sürekliliği, `CORE_MAX_CH` sınırı. | `test_core_kanalUygula_*` | c, g |
| C-03 | Çıkış sahipliği: sahiplik alma, yeniden alma, reddetme, bırakma. | `test_core_sahiplendir_*`, `test_core_serbestBirak_*` | c |
| C-04 | MUX adres eşlemesi 0-7 ve aralık dışı. | `test_core_muxSecimi_allChannels_mapToPins`, `..._outOfRange_leavesRegisterUntouched` | h |
| C-05 | `genx_sayacBittiMi`: 19/20 ms sınırı, yeni pencere. | `test_core_sayacBittiMi_*` | h |
| C-06 | `genx_baskaAktifVarMi`, `genx_hepsiniDurdur`. | `test_core_baskaAktifVarMi_*`, `test_core_hepsiniDurdur_*` | b, c |
| C-07 | `genx_pwrDegeriniOku`: sahiplikten 80 ms sonra okuma, `gPwrYeni` tek çağrı. | `test_core_pwrDegeriniOku_*` | h |
| C-08 | `genx_sendCmd/sendNum`: dolu kuyrukta 20 ms yeniden deneme. | `test_core_sendCmd_*`, `test_core_sendNum_*`, `test_sendNum_queueAvailable_forwardsArguments` | d |
| C-09 | `genx_getVarRetry`: en fazla `NEXTION_MAX_DENEME` kadar deneme. | `test_core_getVarRetry_*` | d, h |
| C-10 | `genx_setPage`: başarıda `gAcikSayfa` güncellenir, hatada korunur. | `test_core_setPage_*` | b, d |
| C-11 | `MODE_BIT`, `NEXTION_TOUCH_KEY` kodlaması. | `test_core_modeBit_enabledAndDisabled`, `test_core_touchKey_encodesPageAndComponent` | b |
| C-12 | `genx_monoAc`, `genx_bipolarAc`, `genx_bipolarKapat`: yalnızca MUX BSRR değeri doğrulanır. | `test_core_monoAc_*`, `test_core_bipolarAc_*`, `test_core_bipolarKapat_*` | a (GAP-01) |

### 6.3 `monopolar.c`

| ID | Davranış | Doğrulayan test | Madde |
|---|---|---|---|
| M-01 | Kanal kaydı ve yapılandırma tabloları. | `test_monopolar_init_registersFourChannelsInOrder`, `test_monopolar_config_*` | c, e |
| M-02 | Yönlendirme: Starta göre yalnızca ilgili kanal çalışır, start düşünce durur. | `test_monopolar_yonet_*` | a, b |
| M-03 | Giriş tarama: kalem/pedal, debounce, başka kanal, plaka aşırı direnci, bırakma. | `test_monopolar_girisTara_*` | b, d, h |
| M-04 | Mod maskeleri ve etkin mod sorgusu. | `test_monopolar_modMask_valuesMatchModelConfig`, `test_monopolar_modEtkinMi_*` | e, g |
| M-05 | `monopolar_polHesap`: ofset ve üst sınırlar. | `test_monopolar_polHesap_*` | h |
| M-06 | `monopolar_endoHesap`: kademe çarpanı, süre kırpma, COAG süre aralığı. | `test_monopolar_endoHesap_*` | h |
| M-07 | `monopolar_modKontrol`: kapalı/tanımsız mod varsayılana döner. | `test_monopolar_modKontrol_*` | d, e |
| M-08 | CUT/BLEND1-3 başlatma, DAC formülü, `yuz_start`, sampling (99/100 ms), koruma eşikleri. | `test_monopolar_cutCut_*`, `test_monopolar_cutBlend1/2/3_*` | b, d, h |
| M-09 | CUT/COAG durdurma sırası, röle ve LED. | `test_monopolar_stopCut_*`, `test_monopolar_stopCoag_*` | a |
| M-10 | Endocut başlatma. | `test_monopolar_cutEndo_*` | a, c |
| M-11 | COAG modları PWM/DAC değerleri, korumalar. | `test_monopolar_yonetCoag_*`, `test_monopolar_coag*_*` | b, h |
| M-12 | Güç kaynağı denetimi eşikleri. | `test_monopolar_yonetCut_powerCheck_*`, `test_monopolar_yonetCoag_powerCheck_*` | d, h |

### 6.4 `bipolar.c`

| ID | Davranış | Doğrulayan test | Madde |
|---|---|---|---|
| B-01 | Kanal kaydı. | `test_bipolar_init_registersBipolar1ChannelsInOrder`, `..._registersFourChannelsInOrder` | c |
| B-02 | Yönlendirme ve durdurma sırası. | `test_bipolar_yonet_*` | a, b |
| B-03 | `bipolar_polHesap`: CUT 185, COAG 150/120, tanımsız mod. | `test_bipolar_polHesap_*` | h |
| B-04 | `bipolar_modKontrol`: kapalı/tanımsız moddan varsayılana dönüş. | `test_bipolar_modKontrol_*` | d, e |
| B-05 | CUT: başlatma, düşük pol ikamesi, koruma başlangıcı (19/20), sahiplik reddi, örnekleme (49/50 ms), yeniden hesap. | `test_bipolar_yonetCut_*` | a, b, d, h |
| B-06 | COAG: aynı yapı ve autostop (üst/alt limit, pedal bayrağı). | `test_bipolar_yonetCoag_*` | a, b, d, h |
| B-07 | Besleme gerilimi denetimi. | `test_bipolar_yonetCut_powerCheck_*`, `test_bipolar_yonetCoag_powerCheck_*`, `test_bipolar_pwrKontrol_wattBelowHvMin_doesNotSetProtection` | d, h |

### 6.5 `main.c`, `touch.c`, `input.c`, `plate.c`, `error.c`, `alarm.c`, `selftest.c`

| ID | Davranış | Doğrulayan test | Madde |
|---|---|---|---|
| MN-01 | Açılış sırası `HAL_Init -> nextion_init -> selftest -> monopolar_init -> bipolar_init -> [sealOn]`, döngü sırası `alarm_yonet -> nextion_process -> plate_yonet -> error_yonet -> touch_yonet -> input_yonet -> genx_pwrDegeriniOku -> monopolar_yonet -> bipolar_yonet`. | `test_main_sequence_bootThenLoopOrderMatchesDesign` | a, b, f |
| MN-02 | Her PWM çıkışı açılışta durdurulur. | `test_main_boot_stopsAllPwmOutputs` | e |
| MN-03 | CCR değerleri. | `test_main_boot_setsPwmCompareValues` | e |
| MN-04 | TIM5 kesmesi açılışta durdurulur. | `test_main_boot_stopsEndocutTimerInterrupt` | e |
| MN-05 | Beyaz ve aktif LED'ler sönük, `VOLUME_1..4` SET. | `test_main_boot_setsInitialLedAndVolumeOutputs` | e |
| MN-06 | Mono1/2, PWR_ON, BIPOLAR_ON, HAND, RF_PWR, SPRAY, PLATE röleleri kapalı. | `test_main_boot_keepsPowerRelaysOff` | e |
| MN-07 | DAC başlatılır (`DAC_CR_EN1`) ve DAC başlamadan değer uygulanmaz. | `test_main_boot_dacStartedAndInitialValueApplied` (`cbGenxDacUygulaBoot` ile birlikte) | a, e |
| MN-08 | ADC DMA hedefi `gAdc1DmaBuff`, uzunluk `ADC_CH_COUNT` = `hadc1.Init.NbrOfConversion`. | `test_main_boot_adcDmaStartedWithConfiguredLength` | c, g |
| MN-09 | `sealOn` komutu, Bipolar2 COAG seal modlarından biri etkin ise gönderilir. | `test_main_boot_sealCommand_dependsOnSealModes` | b |
| MN-10 | Nextion yapılandırması | `test_main_nextionInit_passesExpectedConfig` | e |
| MN-11 | Kontrol edilen her HAL çağrısı hata dönerse `Error_Handler` çalışır. Sonraki kontrol edilen çağrı yapılmaz, DAC ve ADC DMA başlatılmaz. | `test_main_halInitFailure_everyCheckedCall_haltsBeforeUserInit` | d, f |
| MN-12 | `Error_Handler` kesmeleri kapatır ve dönmez. | `test_main_errorHandler_disablesInterruptsAndHalts` | d |
| MN-13 | Ses deseni sayaç sınırları. | `test_main_timPeriodElapsed_beepPattern_boundaries` | h |
| MN-14 | Endocut: çıkış sahibi yok ise işlem yok. | `test_main_timPeriodElapsed_endoMutexNull_doesNothing`, `..._endoStartCleared_doesNothing` | b |
| MN-15 | Endocut CUT fazı: yalnızca CUT DAC değeri (75,1), PWM kapalı. | `..._endoCutPhase_appliesCutDacOnly`, `..._endoLastCutTick_stillCutPhase` | b, h |
| MN-16 | Endocut COAG fazı: CCR1 = 108, PWM açık, COAG DAC değeri (91,754). | `..._endoFirstCoagTick_startsPwmAndAppliesCoagDac`, `..._endoOneTickBeforeEnd_doesNotStopPwm` | b, h |
| MN-17 | Döngü sonu: PWM durur, sayaç 0, ardından yeniden CUT. | `..._endoCycleEnd_stopsPwmAndResetsCounter`, `..._endoFullCycle_followsCutCoagThenRestarts` | a, h |
| T-01 | Dokunma olayı: başka kanal aktifse yok sayılır, geçersiz olay yok sayılır. | `test_touch_yonet_*` | b, d |
| T-02 | Buton -> sayfa yönlendirmesi. | `test_touch_basma_*Buttons_openOwnPages`, `test_touch_basma_backButtons_returnToMainPage` | b |
| T-03 | Pedal seçimi ve görsel yönetimi. | `test_touch_basma_*Pedal_*`, `test_touch_tumPedalKapat_*` | b |
| T-04 | Watt/mod ayar sayfaları: okuma, doğrulama, varsayılana dönüş. | `test_touch_monoWattOk_*`, `test_touch_monoModOk_*`, `test_touch_basma_bipolar*ModOk_*` | b, d |
| T-05 | Program yükleme: sıra, ilerleme, yeniden deneme, plaka/ses düzeltme, hand sahipliği. | `test_touch_veriKayitOku_*` | a, d, e, f |
| T-06 | Bipolar modları/röleleri. | `test_touch_bipolarRoleUygula_*`, `test_touch_bipolarCoagModUygula_*` | b |
| T-07 | Hata sayfası: alarm kapatma, bayrak temizleme. | `test_touch_basma_errorOk_clearsErrorsAndReturnsToMain` | d |
| I-01 | Error-3 (pedal seçilmedi) koşulları. | `test_input_yonet_*` | d |
| I-02 | Bipolar CUT/COAG/tek pedal/hand -> start. | `test_input_bipolar1Cut_*`, `test_input_bipolar1Coag_*`, `test_input_tekPedal_*`, `test_input_hand_*`, `test_input_bipolar2*_*` | b, h |
| P-01 | Plaka direnci hesabı ve eşikleri. | `test_plate_yonet_periodBoundary_updatesLastTick`, `..._ohmCalculation_matchesExpectedTable` | b, h |
| P-02 | Plaka hata sayfası ERROR-01/02/03. | `test_plate_yonet_alarmEnabled_*` | d |
| P-03 | Plaka seçim sayfası güncellemesi. | `test_plate_yonet_platePage_*` | b |
| E-01 | Hata önceliği ERROR-04 > 10 > 08 > 09 > 05 > 06 > 07, tek seferlik gösterim ve erteleme. | `test_error_yonet_*`, `test_error_show_setsAlarmStopsChannelsAndShowsPage` | a, d |
| A-01 | Çalışma sesleri (belirli frekansı oluşturan PSC değerleri), plaka alarmı, düşük öncelikli alarm. | `test_alarm_yonet_*`, `test_alarm_beepBaslat_*`, `test_alarm_beepDurdur_*`, `test_alarm_tonDegistir_*` | a, h |
| S-01 | Açılış testi 3 aşama: başarılı yol, E-14/E-15/E-16, alarm. | `test_selftest_allStagesHealthy_returnsAndTurnsOffRelays`, `..._voltageAboveBoardThreshold_returns`, `..._supplyVoltage2_showsE14AndHalts`, `..._supplyVoltage3_passesSupplyStageAndFailsOnMono`, `..._monoVoltage10_showsE15AndHalts`, `..._bipolarVoltage10_showsE16AndHalts`, `..._error_runsAlarmThenSilencesSound` | f |

---

## 7. Sınıf C ek kriterleri (madde 5.5.4 a-h)

| Madde | Kriter | Mevcut testler | Boşluk |
|---|---|---|---|
| a) Olay sırası | Program ve olay sırası doğru. | `test_bipolar_yonet_cutStartThenRelease_returnsToIdle`, `test_bipolar_yonet_coagStartThenRelease_returnsToIdle`, `test_monopolar_stopCut_executesSequenceInOrder`, `test_touch_veriKayitOku_allSteps_readsInOrderAndReportsProgress`, `test_nextion_txFlow_commandReachesWireAndWaitsForAck`, `test_plate_yonet_alarmEnabled_dual_showsError01`, `test_main_sequence_bootThenLoopOrderMatchesDesign`, `test_main_boot_dacStartedAndInitialValueApplied`, `test_main_timPeriodElapsed_endoFullCycle_followsCutCoagThenRestarts`,`expectErrorDisplay` kullanan `test_error_*` | `test_core_monoAc_*`, `test_core_bipolarAc_*`, `test_core_bipolarKapat_*` HAL sırasını doğrulamaz (GAP-01). `HAL_ADC_Start_DMA` ile `selftest` sırası doğrulanmaz (GAP-11). |
| b) Veri ve kontrol akışı | Veri ve kontrol akışı doğru. | `test_touch_basma_*`, `test_monopolar_yonet_*`, `test_bipolar_yonet_*`, `test_input_*`, `test_nextion_parseRx_*`, `test_nextion_irqHandler_*`, `test_main_timPeriodElapsed_*` (MN-13...MN-17) | Kesme vektörü -> `HAL_TIM_IRQHandler` -> geri çağrı zinciri ve DMA -> `gAdc1DmaBuff` akışı birim testle doğrulanamaz (EX-01). |
| c) Kaynak tahsisi | Çıkış sahipliği, kuyruklar, kanal kaydı. | `test_core_sahiplendir_*`, `test_core_kanalUygula_registryFull_ignoresExtraChannel`, `test_nextion_sendCmd_queueFull_returnsQueueFull`, `test_nextion_frameQueue_overflow_dropsOldestFrame`, `test_main_boot_adcDmaStartedWithConfiguredLength` | - |
| d) Hata işleme | Hata tanımı, izolasyon, kurtarma. | `test_nextion_sendCmdBlocking_ackError_returnsError`, `test_nextion_sendCmdBlocking_noResponse_returnsTimeout`, `test_core_getVarRetry_*`, `test_error_*`, `test_bipolar_yonetCut_ownershipDenied_doesNotStart`, `test_monopolar_cutCut_active_protectionThresholdAtPol100`, `test_main_halInitFailure_everyCheckedCall_haltsBeforeUserInit`, `test_main_errorHandler_disablesInterruptsAndHalts` | `HAL_DAC_Start`, `HAL_ADC_Start_DMA`, `HAL_TIM_PWM_*` dönüşleri kontrol edilmez (PF-18). |
| e) İlklendirme | Değişkenler ve çıkışlar doğru ilklendiriliyor. | `test_nextion_init_validConfig_sendsBkcmdAndReturnsOk`, `test_nextion_hwInit_*`, `test_monopolar_config_*`, `setUp` sıfırlamaları, MN-02...MN-08, MN-10 | - |
| f) Self test | Self test doğru çalışıyor. | `test_selftest_*`, `test_touch_modDogrula_*` | - |
| g) Bellek ve taşma | Taşma önleme. | `test_nextion_sendNum_prefixDoesNotFitBuffer_returnsInvalidParam`, `test_nextion_sendNum_digitsDoNotFitBuffer_returnsInvalidParam`, `test_nextion_getVarBlocking_numericBufferTooSmall_returnsInvalidParam`, `test_nextion_getVarBlocking_stringBufferTooSmall_returnsInvalidParam`, `test_nextion_parseRx_overflowFrame_isDiscardedAndParserRecovers`, `test_nextion_txBuff_full_rejectsPush`, `test_nextion_rxBuff_full_dropsExtraByte`, `test_nextion_sendCmd_tooLongCmd_returnsQueueFull` | - |
| h) Sınır koşulları | Sınır değerleri doğru. | `test_core_sayacBittiMi_boundary19and20ms`, `test_core_pwrDegeriniOku_boundary79and80ms`, `test_plate_yonet_periodBoundary_updatesLastTick`, `test_alarm_yonet_lowPriority_durationBoundary749and750ms`, `test_bipolar_yonetCut_active_samplingBoundary49and50ms`, `test_monopolar_cutCut_active_samplingBoundary99and100ms`, `test_nextion_process_waitAckTimeout_boundary`, `test_main_timPeriodElapsed_endoLastCutTick_stillCutPhase`, `..._endoOneTickBeforeEnd_doesNotStopPwm`, `..._endoCycleEnd_stopsPwmAndResetsCounter` | - |

---

## 8. Doğrulama boşlukları

| ID | Boşluk | Kaynak |
|---|---|---|
| GAP-01 | `test_core.c` içinde `cbHalGpioWritePin` boş gövdelidir. `test_core_monoAc_unknownRelay_skipsRelayWrite` röle portunun `BSRR` değerini kontrol eder, ancak `genx_monoAc` bu registera `HAL_GPIO_WritePin` ile yazdığından (stub boş) assert anlam katmamaktadır. `test_core_monoAc_*` ve `test_core_bipolar*_*` yalnızca MUX `BSRR` değerini doğrular. | `test_core.c` |
| GAP-02 | `bipolar_modEtkinMi` ve `monopolar_modEtkinMi` için `modeId ≥ 32` testi yok (PF-01). | `test_monopolar.c`, `test_bipolar.c` |

---

## 9. İstisna kaydı (EX)

| ID | Kapsam | Gerekçe | Alternatif doğrulama | Durum |
|---|---|---|---|---|
| EX-01 | `stm32f4xx_it.c` | Dosya yalnızca yönlendirir: `USART3_IRQHandler` -> `nextion_irqHandler()`, diğerleri `HAL_*_IRQHandler`. `nextion_irqHandler` içeriği `test_nextion_irqHandler_*` ile doğrulanmıştır. | Entegrasyon testi | _ |
| EX-02 | `main.c`: `SystemClock_Config`, `MX_*_Init` | STM32CubeMX üretimi yapılandırmalar, değerleri yalnızca hedef üzerinde doğrulanabilir.| Entegrasyon, hedef üzerinde | _ |
| EX-03 | Hata durumundaki sonsuz döngüler: `selftest.c` (`GCOVR_EXCL_START/STOP`), `Error_Handler`, `stm32f4xx_it.c` hata işleyicileri | Terminal durum, host'ta çalıştırılamaz (`test_selftest.c` `HAL_TIM_PWM_Stop` stub'ında `longjmp` ile çıkar). | Güvenli durum tanımı ve sistem testi | _ |
| EX-04 | `Drivers/`, `tests/` | `project.yml :gcovr :report_exclude`. HAL SOUP olarak ayrı değerlendirilir. | SOUP değerlendirmesi | _ |
| EX-05 | Sınır değerinin tam eşik değerinde testi: `bipolar_yonetCut` `veri ≥ 90`, `bipolar_yonetCoag` `veri ≥ 120`, `bipolar_pwrKontrol` COAG alt sınırı, `plate_yonet` DUAL 99/100 Ohm, `touch_veriKayitOku` `gSesVeri == 4` | Dalın her iki tarafı farklı değerlerle test edilmiştir: ör. `test_bipolar_yonetCut_active_measuredBelowPol_...` (60), `..._measuredAbove90_...` (136), `test_plate_yonet_dualOhm10to99_...` / `..._dualOhm100OrMore_...` (99 / 151), `..._validVolume_appliesLevel` (2) / `..._invalidVolume_isIgnored` (5). Eşiğin kendisi test edilmemiştir. | Gerekirse eşik testi eklenir | _ |
| EX-06 | Tam sığma sınırları: `nextion_getVarBlocking` (`length+1 == contentSize`, `sizeof(uint32_t) == contentSize`), `nextion_buildNumCmd` tam eşitlik, `nextion_rxParserPush` tam 256 bayt | "Fazla büyük" ve "yetersiz" yönleri test edilmiştir (`...TooSmall...`, `...DoNotFitBuffer...`, `...overflowFrame...`). Tam eşitlik durumu eksiktir. | — | _ |
| EX-07 | Başlangıç değeri testleri: `core.c`, `monopolar.c`, `bipolar.c` global/handle ilk değerleri | Testlerin `setUp` fonksiyonları tüm bu değerleri yeniden atar. Başlangıç değerleri kodda sabit tanımlıdır (`bipolar.c`, `monopolar.c` handle tanımları). | — | _ |
| EX-08 | `bipolar_modEtkinMi` tek test (yalnızca `CUTTING`) | İfade `monopolar_modEtkinMi` ile aynıdır (`1U << modeId` ve maske). Monopolar için `test_monopolar_modEtkinMi_*` çoklu test içerir. `bipolar_modKontrol` testleri (`test_bipolar_modKontrol_*`) farklı modlarla fonksiyonu dolaylı çalıştırır. | — | _ |
| EX-09 | CMock `:compare_data` ile aynı veriyi taşıyan iki kanalın ayırt edilememesi | Araç sınırlamasıdır. `setUp` fonksiyonları kanallara farklı watt değerleri vererek bunu aşar (`test_touch.c`, `test_input.c`). | — | _ |
| EX-10 | Endocut sınırları: `gEndoCutTicks` 5, `gEndoCoagTimer` 150, `uint8_t say` aralığı | ISR aynı ifadeyi her değer için kullanır. `monopolar_endoHesap` kırpmaları ayrıca `test_monopolar_endoHesap_cutDuration_isClampedTo3to5` ve `…_coagDuration_acceptedOnlyIn10to150` ile doğrulanır. En büyük toplam 150 + 5 = 155, `gEndoCutSay` `uint8_t` (`channels_cfg.h`, `monopolar.c`). | — |

---

## 10. Potansiyel bulgular

Her kayıt, madde 9 (problem çözme) kapsamında bir **problem raporu önerisidir.** Henüz onaylı değildir.

| ID | Bulgu | Kod referansı | Test ilişkisi | Önerilen problem raporu |
|---|---|---|---|---|
| PF-01 | `1U << modeId` ifadesi `modeId ≥ 32` için tanımsız davranıştır. `user_mode` ekrandan okunan değerdir ve doğrulanmadan fonksiyona gider. | `monopolar.c: monopolar_modEtkinMi`, `bipolar.c: bipolar_modEtkinMi`, `touch.c: touch_monoModOk` | `test_monopolar_modEtkinMi_undefinedModes_returnFalse` yalnızca 31'e kadar test eder. | "Mod kimliği için potansiyel kaydırma taşması" |
| PF-15 | Uzun komut, `NEXTION_STATUS_INVALID_PARAM` yerine `NEXTION_STATUS_QUEUE_FULL` döndürür. | `nextion.c: cmdQueue_push`, `nextion_sendCmd` | `test_nextion_sendCmd_tooLongCmd_returnsQueueFull` | "Yanıltıcı durum kodu" (düşük öncelik) |
| PF-18 | `HAL_DAC_Start`, `HAL_ADC_Start_DMA` (`(void)`), `HAL_TIM_PWM_Start/Stop` ve `HAL_TIM_Base_Stop_IT` dönüş değerleri kontrol edilmez. Testte stub'lar her zaman `HAL_OK` döner. | `main.c: main`, `HAL_TIM_PeriodElapsedCallback` | `stubHalDacStart`, `stubHalAdcStartDma` | "Kontrol edilmeyen HAL dönüş değerleri" (düşük öncelik) |