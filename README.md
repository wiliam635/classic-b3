# Classic B3

Órgão tonewheel para macOS (Universal) e Windows x64: aplicativo, VST3 e AU (macOS).

- 9 drawbars (um conjunto), percussão (2ª/3ª, soft, slow), vibrato/chorus V1–V3 e C1–C3
- Leslie parado/lento/rápido, drive, key click, leakage, reverb, volume, 7 presets
- MIDI: sustain (CC64), expressão (CC11), volume (CC7), CC1 = Leslie, CC12–20 = drawbars, MIDI Learn
- Tela Rotary: power, microfones, distância, velocidades, aceleração, ganho do tambor, reflexões
- Motor próprio, sem samples e sem código GPL de terceiros

`Source/OrganEngine.*` é independente da interface e do wrapper (parâmetros validados e serializáveis em `ValueTree`),
para ser reutilizado em outros hosts.

## Compilar

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release

JUCE 9.0.0 é baixado automaticamente (sujeito à licença da JUCE).
Os instaladores não são assinados com certificado da Apple/Microsoft: no primeiro uso o sistema pede confirmação.
