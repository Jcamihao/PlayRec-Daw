#pragma once

namespace daw {
// Mensagem de controle vinda de uma porta MIDI: controle (CC) ou nota.
struct MidiEvent {
    bool note = false;  // false: controle (CC)
    int channel = 1;    // 1 a 16
    int number = 0;     // controle ou nota, 0 a 127
    int value = 0;      // valor ou velocidade, 0 a 127 (nota solta = 0)
};
}  // namespace daw
