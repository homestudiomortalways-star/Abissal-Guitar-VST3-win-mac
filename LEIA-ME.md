# Abissal

Plugin de guitarra para metal extremo (VST3, AU no Mac e app Standalone).

Cadeia: entrada > pedal (Boost ou Serra) > cabecote (3 canais, 8x oversampling) > gate >
caixa 4x12 ou seu IR > EQ > dobra estereo > delay > reverb.

A modelagem e feita por DSP. Nao usa capturas neurais de amplificadores reais.

## Gerar o instalavel

### Sem instalar nada (GitHub)
1. Crie um repositorio no GitHub e envie o conteudo desta pasta (inclusive `.github`).
2. Abra a aba **Actions** e rode "Compilar Abissal".
3. Baixe o artefato `Abissal-Windows` ou `Abissal-macOS`.

### No seu computador
Precisa de CMake, git e Visual Studio 2022 (Windows) ou Xcode (Mac).

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

O resultado fica em `build/Abissal_artefacts/Release`.

## Instalar
- Windows: copie `Abissal.vst3` para `C:\Program Files\Common Files\VST3`
- Mac: `Abissal.vst3` em `/Library/Audio/Plug-Ins/VST3`, `Abissal.component` em `/Library/Audio/Plug-Ins/Components`
- Mac: o build nao e assinado. Se o sistema bloquear: `xattr -cr /caminho/do/plugin`

## Como usar
- Ligue a guitarra na entrada de instrumento (Hi-Z), sem outro simulador antes. Use a entrada 1.
- Ajuste a interface para os picos ficarem perto de -12 dB.
- Gate: suba ate o chiado sumir nas pausas, sem cortar as notas longas.
- Standalone no Windows: use driver ASIO ou WASAPI exclusivo para baixa latencia (ASIO exige o SDK da Steinberg;
  numa DAW voce ja usa o ASIO dela).

## Licenca
Usa o JUCE (AGPLv3 ou licenca comercial). Para distribuir ou vender com codigo fechado, veja juce.com.
