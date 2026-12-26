#include "Localization.h"
#include <array>

namespace obelisk::analyzer::state
{
namespace
{
const char* kLangCodes[kLanguageCount] = { "en", "pt-BR", "es", "zh-CN", "ja" };

struct LangStrings
{
    std::array<const char*, static_cast<size_t>(TextId::Count)> items {};
};

const LangStrings& getEnglishStrings()
{
    static const LangStrings s = []
    {
        LangStrings d;
        auto set = [&](TextId id, const char* txt) { d.items[static_cast<size_t>(id)] = txt; };
        set(TextId::TabOverview, "OVERVIEW");
        set(TextId::TabSpectrum, "SPECTRUM");
        set(TextId::TabStereo, "STEREO");
        set(TextId::TabLoudness, "LOUDNESS");
        set(TextId::HeaderFreeze, "FREEZE");
        set(TextId::HeaderFrozen, "FROZEN");
        set(TextId::HeaderReset, "RESET");
        set(TextId::HeaderHelp, "?");
        set(TextId::HeaderSettings, "SETTINGS");

        set(TextId::TooltipLiveCurve, "Shows or hides the real-time input signal spectrum curve.");
        set(TextId::TooltipRefCurve, "Shows or hides the loaded Reference track tonal curve and range.");
        set(TextId::TooltipAvgMaxCurve, "Shows or hides the accumulated or captured Average-Maximum input curve.");
        set(TextId::TooltipLoadRef, "Loads an audio file (.wav, .flac, .mp3, .aiff) as a reference target curve.");
        set(TextId::TooltipClearRef, "Removes the currently loaded reference track curve.");
        set(TextId::TooltipCaptureAvg, "Locks a snapshot of the current Average-Max curve without hiding REF.");
        set(TextId::TooltipMatchRef, "Automatically aligns Reference loudness level to match your incoming audio.");
        set(TextId::TooltipClearAvg, "Resets the accumulated Average-Max curve and releases CAPTURE.");
        set(TextId::TooltipClearBands, "Disables all band Solo (S) and Mute (M) filters to restore Bit-Transparent bypass.");
        set(TextId::TooltipBandStrip, "Solo (S) or Mute (M) the 7 mix bands: 20-60, 60-250, 250-500, 500-2k, 2k-6k, 6k-12k, 12k-20k Hz.");
        set(TextId::TooltipRtaMode, "Real-Time Analyzer showing live frequency balance (20 Hz - 20 kHz, or 10 Hz - 40 kHz in Full Range).");
        set(TextId::TooltipSpecMode, "Spectrogram showing frequency energy over time.");
        set(TextId::TooltipRtaEngine, "Switches between FFT octave resolution (1, 1/3, 1/6, 1/9) and constant-Q ear bands (40/20/10 Hz).");
        set(TextId::TooltipRtaDetector, "Switches RTA detector between RMS averaging and Peak hold decay.");
        set(TextId::TooltipWeighting, "Selects weighting curve: Flat (unweighted), dBA, dBB, or dBC.");
        set(TextId::TooltipRtaChannel, "Selects input channels to analyze: L+R Energy, L/R Dual, L Only, R Only, or Mid/Side.");
        set(TextId::TooltipRtaRange, "Sets RTA vertical dB range (-90..0, -60..0, or -120..+6 dB).");
        set(TextId::TooltipRtaRelease, "Sets RTA release decay speed (250 ms, 500 ms, or 1 s).");
        set(TextId::TooltipResetZoom, "Double-click plot to reset frequency and dB zoom back to default view.");
        set(TextId::TooltipSgSize, "Sets Spectrogram FFT resolution (2048 to 32768 samples).");
        set(TextId::TooltipSgOverlap, "Sets Spectrogram frame overlap factor (2x, 4x, 8x, or 16x).");
        set(TextId::TooltipSgWindow, "Window shaping function (Blackman-Harris, Hann, Flat Top, or Rectangular without windowing for maximum bin sharpness).");
        set(TextId::TooltipSgChannel, "Selects Spectrogram source channel (L+R, L, or R).");
        set(TextId::TooltipSgHold, "Freezes Spectrogram scrolling at the current frame.");
        set(TextId::TooltipSgReset, "Clears the Spectrogram history.");

        set(TextId::TooltipSpdMode, "Stereo Position Display: plots stereo energy angle (center up, L/R +/-45 deg, anti-phase >60 deg).");
        set(TextId::TooltipScopeMode, "Phase Scope: displays real-time L/R phase alignment and stereo spread.");
        set(TextId::TooltipScopeLines, "Switches Phase Scope rendering between connected Lines and Dots.");
        set(TextId::TooltipScopeNorm, "Normalizes Phase Scope gain so low-level signals remain easy to read.");
        set(TextId::TooltipScopePers, "Adjusts Phase Scope trail duration (Low, Medium, High).");
        set(TextId::TooltipScopeRes, "Adjusts Phase Scope point density (Low, Medium, High).");
        set(TextId::TooltipCorrelator, "Phase Correlator (-1 to +1): +1 = mono, 0..+1 = stereo, <0 = mono cancellation.");
        set(TextId::TooltipMidSide, "Compares Mid (center mono) and Side (stereo difference) RMS energy.");
        set(TextId::TooltipStereoWidth, "Displays estimated stereo width percentage derived from L/R correlation.");
        set(TextId::TooltipVuMeter, "VU Meter (300 ms average): measures average perceived loudness and dynamics.");
        set(TextId::TooltipPpmMeter, "PPM Meter (fast response): tracks short peaks and transients.");
        set(TextId::TooltipVuRef, "Calibrates 0 dB reference for VU and PPM (-20, -18, -14, or -12 dBFS).");
        set(TextId::TooltipLufsDecoupled, "Cycles the numeric readout mode independently from the Short-Term LUFS bar.");
        set(TextId::TooltipLufsTarget, "Selects ITU-R BS.1770-4 broadcast or streaming target loudness.");
        set(TextId::TooltipLufsHistory, "Plots Short-Term LUFS over time against the selected loudness target.");
        set(TextId::TooltipCrestDr, "Shows Crest Factor (Peak minus RMS) and Dynamic Range in dB.");
        set(TextId::TooltipTruePeak, "Switches Peak bars between 4x True Peak (inter-sample detection) and Sample Peak.");
        set(TextId::TooltipPeakScale, "Selects Peak meter scale (-90..0, -50..+5, -60..0Z, -50..0, K-20, K-14, K-12, dBFS+3).");
        set(TextId::TooltipSumMeter, "L+R - 6 dB Sum meter readout. Click to reset peak hold.");
        set(TextId::TooltipOverLed, "OVER indicator: activates after more than 3 consecutive 0 dBFS samples. Click to clear.");
        set(TextId::TooltipPeakHoldReset, "Peak Hold value for this channel. Click to reset hold individually.");
        set(TextId::TooltipBitTransparent, "Bit-Transparent passthrough when all S/M filters are off; active monitoring when filtering.");
        set(TextId::TooltipLanguage, "Cycles interface language (EN, PT-BR, ES, ZH-CN, JA).");

        set(TextId::HelpDialogTitle, "FUNCTION GUIDE - MONOLITH ANALYZER");
        set(TextId::HelpShowTooltipsToggle, "Show hover tooltips");
        set(TextId::HelpCloseButton, "CLOSE");
        set(TextId::HelpCardAudibleTitle, "1. Audible Range & Full Range Toggle");
        set(TextId::HelpCardAudibleBody, "Default spectrum shows 20 Hz - 20 kHz with Multi-Rate FFT (16384 sub + 2048 high) and Nyquist cutoff. Enable 10-40 kHz Full Range in MODE or Settings when needed.");
        set(TextId::HelpCardCurvesTitle, "2. LIVE, M/S, REF, AVG MAX & IPC");
        set(TextId::HelpCardCurvesBody, "Compare live input (LIVE), Mid/Side (M/S), loaded audio files via LOAD REF or Drag-and-Drop (REF), peak-average snapshots (CAPTURE), and up to 6 open or closed tracks simultaneously (IPC).");
        set(TextId::HelpCardBandsTitle, "3. 7-Band Audition (S/M) & Sweep Solo");
        set(TextId::HelpCardBandsBody, "Solo (S) or Mute (M) the 7 mix bands (20-60-250-500-2k-6k-12k-20k Hz), or hold Ctrl+Drag on the plot (wheel = Q) for focused audition. Bypassed bit-exact when off.");
        set(TextId::HelpCardRtaSpecTitle, "4. MODE Controls & Spectrogram Contrast");
        set(TextId::HelpCardRtaSpecBody, "MODE adjusts Slope, FFT Size, Smoothing, Window (Blackman-Harris to Rectangular), Overlap, Read Type, and Spectrogram Floor/Ceil dB range. Right-click copies Hz + note.");
        set(TextId::HelpCardStereoTitle, "5. SPD, Phase Scope & Multiband Correlation");
        set(TextId::HelpCardStereoBody, "Inspect stereo energy angle (SPD), L/R phase shape (Phase Scope), 3s L/R Balance, Mid/Side levels, and LOW/MID/HIGH phase correlation to ensure mono compatibility.");
        set(TextId::HelpCardVuPpmTitle, "6. VU Meter, PPM & Scale Modes");
        set(TextId::HelpCardVuPpmBody, "Monitor perceived average level with VU (300 ms) and fast transients with PPM, calibrated from -20 to -12 dBFS plus K-20, K-14, K-12, and dBFS+3 meter scales.");
        set(TextId::HelpCardPeakLufsTitle, "7. Peak, 4x True Peak, OVER & LUFS");
        set(TextId::HelpCardPeakLufsBody, "Track L/R/Sum Peak or 4x True Peak, >3 consecutive 0 dBFS OVER alerts, independent Short-Term LUFS bar, Momentary/Integrated/LRA/Crest Factor, and broadcast/streaming targets.");
        set(TextId::HelpCardBitTransTitle, "8. Presets, A/B Comparison, FREEZE & RESET");
        set(TextId::HelpCardBitTransBody, "Switch 7 factory presets or save unlimited custom User Presets (+ / x). Use A/B to compare two setups instantly, FREEZE to pause curves, and RESET to clear holds and history.");

        set(TextId::SettingsTitle, "MONOLITH ANALYZER | SETTINGS");
        set(TextId::SettingsClose, "CLOSE");
        set(TextId::MenuShowTooltips, "Show Hover Tooltips");
        set(TextId::MenuLanguage, "Language");
        set(TextId::MenuReportBug, "Report a Bug (GitHub)...");
        set(TextId::MenuCopySystemInfo, "Copy System Diagnostics");
        set(TextId::StatusBitTransparent, "BIT-TRANSPARENT");
        set(TextId::StatusAuditionActive, "BAND AUDITION ACTIVE");
        return d;
    }();
    return s;
}

const LangStrings& getPortugueseStrings()
{
    static const LangStrings s = []
    {
        LangStrings d = getEnglishStrings();
        auto set = [&](TextId id, const char* txt) { d.items[static_cast<size_t>(id)] = txt; };
        set(TextId::HeaderFreeze, "CONGELAR");
        set(TextId::HeaderFrozen, "CONGELADO");
        set(TextId::HeaderReset, "LIMPAR");
        set(TextId::HeaderSettings, "CONFIG");

        set(TextId::TooltipLiveCurve, "Mostra ou oculta a curva ao vivo do sinal de entrada.");
        set(TextId::TooltipRefCurve, "Mostra ou oculta a curva tonal da faixa de referencia carregada.");
        set(TextId::TooltipAvgMaxCurve, "Mostra ou oculta a curva de media maxima acumulada ou capturada.");
        set(TextId::TooltipLoadRef, "Carrega um arquivo de audio (.wav, .flac, .mp3, .aiff) como referencia tonal.");
        set(TextId::TooltipClearRef, "Remove a curva da faixa de referencia carregada.");
        set(TextId::TooltipCaptureAvg, "Trava uma foto da curva media maxima atual sem esconder a curva REF.");
        set(TextId::TooltipMatchRef, "Alinha automaticamente o nivel da curva REF ao volume da sua mix.");
        set(TextId::TooltipClearAvg, "Zera a curva media maxima acumulada e solta o CAPTURE.");
        set(TextId::TooltipClearBands, "Desliga todos os filtros Solo (S) e Mute (M), restaurando passagem bit-transparent.");
        set(TextId::TooltipBandStrip, "Solo (S) ou Mute (M) nas 7 faixas: 20-60, 60-250, 250-500, 500-2k, 2k-6k, 6k-12k e 12k-20k Hz.");
        set(TextId::TooltipRtaMode, "Analisador de espectro em tempo real (20 Hz a 20 kHz, ou 10 Hz a 40 kHz com Full Range).");
        set(TextId::TooltipSpecMode, "Espectrograma que mostra energia por frequencia ao longo do tempo.");
        set(TextId::TooltipRtaEngine, "Alterna entre resolucao FFT por oitava (1, 1/3, 1/6, 1/9) e bandas auditivas (40/20/10 Hz).");
        set(TextId::TooltipRtaDetector, "Alterna detector entre media RMS e retencao de pico.");
        set(TextId::TooltipWeighting, "Seleciona ponderacao: Flat (linear), dBA, dBB ou dBC.");
        set(TextId::TooltipRtaChannel, "Seleciona canais analisados: L+R Energia, L/R Dual, L, R ou Mid/Side.");
        set(TextId::TooltipRtaRange, "Define a escala vertical de dB (-90..0, -60..0 ou -120..+6 dB).");
        set(TextId::TooltipRtaRelease, "Define a velocidade de queda da curva (250 ms, 500 ms ou 1 s).");
        set(TextId::TooltipResetZoom, "Duplo clique no grafico restaura o zoom padrao.");
        set(TextId::TooltipSgSize, "Define o tamanho da FFT do Espectrograma (2048 a 32768 amostras).");
        set(TextId::TooltipSgOverlap, "Define a sobreposicao de quadros do Espectrograma (2x, 4x, 8x ou 16x).");
        set(TextId::TooltipSgWindow, "Funcao de janela FFT. Retangular (Sem janela) nao suaviza as bordas do bloco FFT.");
        set(TextId::TooltipSgChannel, "Seleciona o canal do Espectrograma (L+R, L ou R).");
        set(TextId::TooltipSgHold, "Pausa o avanco do Espectrograma no quadro atual.");
        set(TextId::TooltipSgReset, "Limpa o historico do Espectrograma.");

        set(TextId::TooltipSpdMode, "SPD: mostra distribuicao espacial do sinal estereo (centro, L/R e anti-fase >60 graus).");
        set(TextId::TooltipScopeMode, "Phase Scope: mostra a relacao de fase entre L e R em tempo real.");
        set(TextId::TooltipScopeLines, "Alterna o desenho do Scope entre linhas continuas e pontos.");
        set(TextId::TooltipScopeNorm, "Normaliza a amplitude visual do Scope para facilitar leitura de sinais baixos.");
        set(TextId::TooltipScopePers, "Ajusta duracao do rastro no Scope (Baixa, Media, Alta).");
        set(TextId::TooltipScopeRes, "Ajusta densidade de pontos do Scope (Baixa, Media, Alta).");
        set(TextId::TooltipCorrelator, "Correlacao de fase (-1 a +1): +1 = mono, 0..+1 = estereo, <0 = cancelamento em mono.");
        set(TextId::TooltipMidSide, "Compara nivel RMS entre Mid (centro) e Side (laterais).");
        set(TextId::TooltipStereoWidth, "Estima a largura estereo em porcentagem a partir da correlacao L/R.");
        set(TextId::TooltipVuMeter, "Medidor VU (media 300 ms): acompanha volume medio percebido e dinamica.");
        set(TextId::TooltipPpmMeter, "Medidor PPM (resposta rapida): ideal para detectar picos e transientes curtos.");
        set(TextId::TooltipVuRef, "Calibra o 0 dB de referencia do VU/PPM (-20, -18, -14 ou -12 dBFS).");
        set(TextId::TooltipLufsDecoupled, "Alterna o tipo de leitura numerica de LUFS independente da barra Short-Term.");
        set(TextId::TooltipLufsTarget, "Seleciona o alvo de loudness ITU-R BS.1770-4 (Broadcast ou Streaming).");
        set(TextId::TooltipLufsHistory, "Mostra o historico recente de Short-Term LUFS comparado ao alvo.");
        set(TextId::TooltipCrestDr, "Mostra Crest Factor (Pico menos RMS) e Dynamic Range em dB.");
        set(TextId::TooltipTruePeak, "Alterna barras entre True Peak 4x (picos entre amostras) e Sample Peak.");
        set(TextId::TooltipPeakScale, "Seleciona escala dos medidores (-90..0, -50..+5, -60..0Z, -50..0, K-20, K-14, K-12, dBFS+3).");
        set(TextId::TooltipSumMeter, "Medidor da soma L+R - 6 dB. Clique no valor para zerar o pico maximo.");
        set(TextId::TooltipOverLed, "Indicador OVER: acende apos mais de 3 amostras seguidas em 0 dBFS. Clique para limpar.");
        set(TextId::TooltipPeakHoldReset, "Pico maximo registrado neste canal. Clique para zerar apenas este canal.");
        set(TextId::TooltipBitTransparent, "Audio 100% bit-transparent com S/M desligados; monitoracao filtrada quando ativos.");
        set(TextId::TooltipLanguage, "Alterna idioma da interface (EN, PT-BR, ES, ZH-CN, JA).");

        set(TextId::HelpDialogTitle, "GUIA DE FUNCOES - MONOLITH ANALYZER");
        set(TextId::HelpShowTooltipsToggle, "Mostrar dicas ao passar o mouse");
        set(TextId::HelpCloseButton, "FECHAR");
        set(TextId::HelpCardAudibleTitle, "1. Faixa Audivel (20-20k) e Full Range");
        set(TextId::HelpCardAudibleBody, "Por padrao exibe 20 Hz a 20 kHz com corte real em Nyquist (fs/2) e analise Multi-Rate. Ative 10-40 kHz em MODE ou Config se precisar inspecionar extremos.");
        set(TextId::HelpCardCurvesTitle, "2. LIVE, M/S, REF, AVG MAX e IPC");
        set(TextId::HelpCardCurvesBody, "Alterne sinal ao vivo (LIVE), Mid/Side (M/S), referencia por arquivo ou arraste (REF), captura de media maxima (CAPTURE) e ate 6 subgrupos/faixas simultaneos mesmo com janelas fechadas (IPC).");
        set(TextId::HelpCardBandsTitle, "3. 7 Faixas (S/M) e Band-Pass Sweep");
        set(TextId::HelpCardBandsBody, "Use S/M nas 7 regioes (20-60-250-500-2k-6k-12k-20k Hz) ou segure Ctrl+Arraste no grafico (scroll = Q) para ouvir qualquer frequencia isolada.");
        set(TextId::HelpCardRtaSpecTitle, "4. Editor MODE e Contraste do SPEC");
        set(TextId::HelpCardRtaSpecBody, "MODE ajusta Slope, FFT, Suavizacao, Janela (Blackman-Harris ate Retangular), Overlap, Read Type e Floor/Ceil do Espectrograma. Botao direito copia Hz e nota.");
        set(TextId::HelpCardStereoTitle, "5. SPD, Phase Scope e Correlacao Multibanda");
        set(TextId::HelpCardStereoBody, "Analise angulo estereo (SPD), fase L/R (Phase Scope), Balanco L/R 3s, niveis Mid/Side e correlacao em GRAVE/MEDIO/AGUDO para proteger o mono.");
        set(TextId::HelpCardVuPpmTitle, "6. VU Meter, PPM e Escalas K-System");
        set(TextId::HelpCardVuPpmBody, "Acompanhe volume medio percebido no VU (300 ms) e transientes rapidos no PPM, com calibracao (-20..-12 dBFS) e escalas K-20, K-14, K-12 e dBFS+3.");
        set(TextId::HelpCardPeakLufsTitle, "7. Peak, True Peak (4x), OVER e LUFS");
        set(TextId::HelpCardPeakLufsBody, "Medidores L/R/Soma com True Peak 4x, alerta OVER (>3 amostras em 0 dBFS), barra Short-Term (3s), leituras Momentary/Integrated/LRA/DR e alvos Broadcast/Streaming.");
        set(TextId::HelpCardBitTransTitle, "8. Presets, A/B, CONGELAR e LIMPAR");
        set(TextId::HelpCardBitTransBody, "Use os 7 presets ou salve quantos presets proprios quiser (+ / x). Compare dois ajustes com A/B, pause com CONGELAR e zere picos e historico em LIMPAR.");

        set(TextId::SettingsTitle, "MONOLITH ANALYZER | CONFIGURACOES");
        set(TextId::SettingsClose, "FECHAR");
        set(TextId::MenuShowTooltips, "Mostrar Tooltips");
        set(TextId::MenuLanguage, "Idioma");
        set(TextId::MenuReportBug, "Reportar Bug (GitHub)...");
        set(TextId::MenuCopySystemInfo, "Copiar Diagnostico do Sistema");
        set(TextId::StatusBitTransparent, "BIT-TRANSPARENT");
        set(TextId::StatusAuditionActive, "AUDICAO DE FAIXA ATIVA");
        return d;
    }();
    return s;
}

const LangStrings& getSpanishStrings()
{
    static const LangStrings s = []
    {
        LangStrings d = getEnglishStrings();
        auto set = [&](TextId id, const char* txt) { d.items[static_cast<size_t>(id)] = txt; };
        set(TextId::HeaderFreeze, "CONGELAR");
        set(TextId::HeaderFrozen, "CONGELADO");
        set(TextId::HeaderReset, "REINICIAR");
        set(TextId::HelpDialogTitle, "GUIA DE FUNCIONES - MONOLITH ANALYZER");
        set(TextId::HelpShowTooltipsToggle, "Mostrar ayuda al pasar el cursor");
        set(TextId::HelpCloseButton, "CERRAR");
        set(TextId::SettingsTitle, "MONOLITH ANALYZER | AJUSTES");
        set(TextId::SettingsClose, "CERRAR");
        set(TextId::MenuShowTooltips, "Mostrar Tooltips");
        set(TextId::MenuLanguage, "Idioma");
        set(TextId::MenuReportBug, "Reportar Error (GitHub)...");
        set(TextId::MenuCopySystemInfo, "Copiar Info del Sistema");
        set(TextId::StatusAuditionActive, "AUDICION DE BANDA ACTIVA");
        return d;
    }();
    return s;
}

const LangStrings& getChineseStrings()
{
    static const LangStrings s = []
    {
        LangStrings d = getEnglishStrings();
        auto set = [&](TextId id, const char* txt) { d.items[static_cast<size_t>(id)] = txt; };
        set(TextId::HeaderFreeze, "冻结");
        set(TextId::HeaderFrozen, "已冻结");
        set(TextId::HeaderReset, "重置");
        set(TextId::HelpDialogTitle, "功能指南 - MONOLITH ANALYZER");
        set(TextId::HelpShowTooltipsToggle, "悬停显示提示");
        set(TextId::HelpCloseButton, "关闭");
        set(TextId::SettingsTitle, "MONOLITH ANALYZER | 设置");
        set(TextId::SettingsClose, "关闭");
        set(TextId::MenuShowTooltips, "显示提示");
        set(TextId::MenuLanguage, "语言");
        set(TextId::MenuReportBug, "报告问题 (GitHub)...");
        set(TextId::MenuCopySystemInfo, "复制系统诊断");
        return d;
    }();
    return s;
}

const LangStrings& getJapaneseStrings()
{
    static const LangStrings s = []
    {
        LangStrings d = getEnglishStrings();
        auto set = [&](TextId id, const char* txt) { d.items[static_cast<size_t>(id)] = txt; };
        set(TextId::HeaderFreeze, "フリーズ");
        set(TextId::HeaderFrozen, "停止中");
        set(TextId::HeaderReset, "リセット");
        set(TextId::HelpDialogTitle, "機能ガイド - MONOLITH ANALYZER");
        set(TextId::HelpShowTooltipsToggle, "ホバー時にヒントを表示");
        set(TextId::HelpCloseButton, "閉じる");
        set(TextId::SettingsTitle, "MONOLITH ANALYZER | 設定");
        set(TextId::SettingsClose, "閉じる");
        set(TextId::MenuShowTooltips, "ツールチップを表示");
        set(TextId::MenuLanguage, "言語");
        set(TextId::MenuReportBug, "バグを報告 (GitHub)...");
        set(TextId::MenuCopySystemInfo, "システム情報をコピー");
        return d;
    }();
    return s;
}
} // namespace

const char* languageCode(Language lang) noexcept
{
    const int idx = std::clamp(static_cast<int>(lang), 0, kLanguageCount - 1);
    return kLangCodes[idx];
}

juce::String languageNativeName(Language lang)
{
    switch (lang)
    {
        case Language::English:           return "English (EN)";
        case Language::PortugueseBR:      return juce::String::fromUTF8("Português (PT-BR)");
        case Language::Spanish:           return juce::String::fromUTF8("Español (ES)");
        case Language::ChineseSimplified: return juce::String::fromUTF8("简体中文 (ZH-CN)");
        case Language::Japanese:          return juce::String::fromUTF8("日本語 (JA)");
        default:                          return "English (EN)";
    }
}

Language parseLanguageCode(const juce::String& code) noexcept
{
    const auto trimmed = code.trim();
    if (trimmed.equalsIgnoreCase("pt-BR") || trimmed.equalsIgnoreCase("pt"))
        return Language::PortugueseBR;
    if (trimmed.equalsIgnoreCase("es"))
        return Language::Spanish;
    if (trimmed.equalsIgnoreCase("zh-CN") || trimmed.equalsIgnoreCase("zh"))
        return Language::ChineseSimplified;
    if (trimmed.equalsIgnoreCase("ja") || trimmed.equalsIgnoreCase("jp"))
        return Language::Japanese;
    return Language::English;
}

bool isCjkLanguage(Language lang) noexcept
{
    return lang == Language::ChineseSimplified || lang == Language::Japanese;
}

juce::String getText(TextId id, Language lang)
{
    const size_t idx = static_cast<size_t>(id);
    if (idx >= static_cast<size_t>(TextId::Count))
        return {};

    const LangStrings* table = &getEnglishStrings();
    switch (lang)
    {
        case Language::PortugueseBR:      table = &getPortugueseStrings(); break;
        case Language::Spanish:           table = &getSpanishStrings(); break;
        case Language::ChineseSimplified: table = &getChineseStrings(); break;
        case Language::Japanese:          table = &getJapaneseStrings(); break;
        case Language::English:
        default:                          table = &getEnglishStrings(); break;
    }

    const char* raw = table->items[idx];
    if (raw == nullptr)
        raw = getEnglishStrings().items[idx];
    return juce::String::fromUTF8(raw != nullptr ? raw : "");
}

juce::File getGlobalSettingsFile()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "MonolithSettings";
    opts.filenameSuffix = ".settings";
    opts.folderName = "InSoundAudio";
    opts.osxLibrarySubFolder = "Application Support";
    return opts.getDefaultFile();
}

Language loadLanguagePreferenceFromFile(const juce::File& file) noexcept
{
    if (!file.existsAsFile())
        return Language::English;

    juce::PropertiesFile props(file, juce::PropertiesFile::Options{});
    return parseLanguageCode(props.getValue("language", "en"));
}

bool saveLanguagePreferenceToFile(const juce::File& file, Language lang) noexcept
{
    const auto parent = file.getParentDirectory();
    if (!parent.exists())
        parent.createDirectory();

    juce::PropertiesFile props(file, juce::PropertiesFile::Options{});
    props.setValue("language", languageCode(lang));
    return props.save();
}

Language loadGlobalLanguagePreference() noexcept
{
    return loadLanguagePreferenceFromFile(getGlobalSettingsFile());
}

void saveGlobalLanguagePreference(Language lang) noexcept
{
    saveLanguagePreferenceToFile(getGlobalSettingsFile(), lang);
}

juce::String buildSystemInfoReport(const SystemInfoContext& ctx)
{
    juce::String report;
    report << "Plugin: MONOLITH ANALYZER v" << (ctx.version.isNotEmpty() ? ctx.version : "1.0.0") << "\n";
    report << "Brand: InSound audio (OBELISK DSP)\n";
    report << "Format: " << (ctx.formatName.isNotEmpty() ? ctx.formatName : "Standalone/Test") << "\n";
    report << "Sample Rate: " << juce::String(ctx.sampleRate, 1) << " Hz\n";
    report << "Block Size: " << ctx.blockSize << " samples\n";
    report << "Language: " << languageCode(ctx.language) << "\n";
    report << "OS: " << juce::SystemStats::getOperatingSystemName() << "\n";
    return report;
}

juce::URL buildBugReportUrl(const SystemInfoContext& ctx)
{
    const juce::String body = "### Bug Description\n\n\n### System Info\n```\n"
                            + buildSystemInfoReport(ctx) + "```\n";
    return juce::URL(kBugReportBaseUrl)
        .withParameter("title", "[MONOLITH ANALYZER] ")
        .withParameter("body", body);
}
} // namespace obelisk::analyzer::state
