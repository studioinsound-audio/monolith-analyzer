# MONOLITH ANALYZER — InSound audio

**MONOLITH ANALYZER v1.0.0** is a surgical, bit-transparent real-time audio metering and analysis plugin (**VST3 / AU / LV2**) built with **C++20**, **JUCE 8.0.18**, and a **100% pure 2D vector industrial-light interface** (`1040×585` proportional scaling).

> Analisador e medidor de áudio cirúrgico e bit-transparente da linha **MONOLITH** (**InSound audio**), com espectro FFT multi-taxa, espectrograma circular, análise estéreo/fase, loudness **ITU-R BS.1770-4** e sobreposição IPC multi-faixa para até 6 instâncias simultâneas.

---

## Principais Recursos / Key Features

- **Espectro & Espectrograma / Spectrum & Spectrogram:**
  - Motor FFT Multi-Rate (até `32768` samples) com agrupamento de pico por intervalo logarítmico (Voronoi) para precisão simultânea em subgraves e agudos.
  - Slope ajustável (`0.0` a `6.0 dB/oct`), Smoothing (`Off` a `1/2 Oct`), janelamento selecionável (`Blackman-Harris`, `Nuttall`, `Hann`, `Flat Top`) e Overlap (`50%` a `93.75%`).
  - Foco audível padrão `20 Hz – 20 kHz` com opção estendida `10 Hz – 40 kHz`, corte estrito em Nyquist (`fs/2`), zoom 2D livre, modo `SUB-FOCUS` (`20–200 Hz`), leitura de frequência + nota musical no cursor e espectrograma circular sem alocações em tempo real com controle de `Floor` / `Ceil`.
- **Curvas Independentes & Referência / Independent Curves & Reference:**
  - Curvas `LIVE`, `REF` (carregamento de arquivo de áudio ou *drag & drop* como faixa de referência *Ghost Curve* + `Match REF`) e `AVG MAX` (`CAPTURE`), todas com cores distintas e alternância independente.
  - Modos de canal `L+R Energy`, `L/R Dual`, `L Only`, `R Only` e `Mid / Side`.
- **Audição por 7 Bandas & Sweep Solo / 7-Band Audition & Sweep Solo:**
  - Crossover Linkwitz-Riley de 4ª ordem alinhado em fase nas faixas `20–60`, `60–250`, `250–500`, `500–2k`, `2k–6k`, `6k–12k` e `12k–20k Hz`, com botões `S`/`M` e filtro band-pass `Ctrl+Drag` (roda do mouse ajusta Q).
  - Caminho rápido **100% bit-transparente** quando nenhum filtro de audição está ativo.
- **IPC Multi-Faixa (até 6 instâncias) / Multi-Track IPC (up to 6 tracks):**
  - Descoberta automática de outras instâncias do **MONOLITH ANALYZER** na sessão, com sobreposição simultânea de até **6 curvas** no mesmo gráfico, seletor de **6 cores** e atualização em segundo plano para subgrupos com janela fechada.
- **Estéreo, Fase & Loudness / Stereo, Phase & Loudness:**
  - Goniômetro / Display de Posição Estéreo com indicação anti-fase, correlação de fase multibanda e medidores `Mid/Side`.
  - Medidor **LUFS ITU-R BS.1770-4** (Momentary, Short-Term, Integrated, Max, LRA), **True Peak 4×**, RMS/Crest Factor, alerta **OVER** (`> 3` amostras consecutivas em `>= 0 dBFS`), e medidores **VU / PPM** com referência configurável.
- **Presets, A/B & Idiomas / Presets, A/B & Languages:**
  - 7 presets de fábrica + presets ilimitados de usuário em XML, comparação A/B e 5 idiomas (`EN`, `PT-BR`, `ES`, `ZH-CN`, `JA`).

---

## Instalação / Installation

### Windows (x64 — VST3)
1. Baixe `MONOLITH-ANALYZER-Windows-x64-VST3.zip` na página de *Releases* e extraia o conteúdo.
2. Execute `.\install_vst3.ps1` no PowerShell como Administrador **ou** copie manualmente `MONOLITH ANALYZER.vst3` para:
   ```text
   C:\Program Files\Common Files\VST3\
   ```
3. Re-escaneie os plugins na sua DAW.

### macOS (Universal Apple Silicon + Intel — AU & VST3)
1. Baixe `MONOLITH-ANALYZER-macOS-Universal-AU-VST3.zip` e extraia.
2. Copie `MONOLITH ANALYZER.component` para `/Library/Audio/Plug-Ins/Components/` e/ou `MONOLITH ANALYZER.vst3` para `/Library/Audio/Plug-Ins/VST3/`.
3. Remova o atributo de quarentena (se necessário):
   ```bash
   sudo xattr -cr "/Library/Audio/Plug-Ins/Components/MONOLITH ANALYZER.component"
   sudo xattr -cr "/Library/Audio/Plug-Ins/VST3/MONOLITH ANALYZER.vst3"
   ```

### Linux (x64 — VST3 & LV2)
1. Baixe `MONOLITH-ANALYZER-Linux-x64-VST3-LV2.zip` e extraia.
2. Copie `MONOLITH ANALYZER.vst3` para `~/.vst3/` e/ou `MONOLITH ANALYZER.lv2` para `~/.lv2/`.

---

## Compilando do Código-Fonte / Building from Source

```bash
git clone https://github.com/studioinsound-audio/monolith-analyzer.git
cd monolith-analyzer

git clone --depth 1 --branch 8.0.18-security https://github.com/juce-framework/JUCE.git third_party/JUCE

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

---

## Licença / License

Este projeto é distribuído sob a licença **GNU Affero General Public License v3.0 (AGPL-3.0)** — veja [LICENSE](LICENSE).

As fontes tipográficas embutidas (`Urbanist`, `Montserrat`, `Poppins`) são distribuídas sob a licença **SIL Open Font License 1.1**.
