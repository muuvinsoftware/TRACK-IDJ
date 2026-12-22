#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "util/types.h"

namespace mixxx {

/// Limitador com antecipacao (anti clipping) para uma saida estereo.
///
/// O som passa por um atraso de kLookaheadFrames (cerca de 1,5 ms a
/// 44,1 kHz). Assim o limitador ve um pico antes de ele sair e abaixa o
/// volume aos poucos ate la, em vez de cortar o volume de uma vez no
/// proprio pico (o que distorce). Abaixo do teto nada muda: o ganho fica
/// em 1 e o som sai identico, so atrasado. Uma trava final garante que
/// nenhuma amostra passe do teto, entao a placa de som nunca recebe som
/// estourado.
class LookaheadLimiter {
  public:
    static constexpr std::size_t kLookaheadFrames = 64;

    void process(CSAMPLE* pBuffer, std::size_t bufferSize) {
        for (std::size_t i = 0; i + 1 < bufferSize; i += 2) {
            const CSAMPLE inLeft = pBuffer[i];
            const CSAMPLE inRight = pBuffer[i + 1];
            const CSAMPLE peak = std::max(std::abs(inLeft), std::abs(inRight));
            const CSAMPLE_GAIN needed = peak > kCeiling ? kCeiling / peak : 1.0f;

            // A amostra que sai agora entrou kLookaheadFrames atras
            const CSAMPLE outLeft = m_delay[m_pos * 2];
            const CSAMPLE outRight = m_delay[m_pos * 2 + 1];
            m_delay[m_pos * 2] = inLeft;
            m_delay[m_pos * 2 + 1] = inRight;
            m_needed[m_pos] = needed;
            m_pos = (m_pos + 1) % kLookaheadFrames;

            // Menor ganho necessario na janela que ainda vai sair
            if (needed < m_windowMin) {
                m_windowMin = needed;
                m_windowMinAge = 0;
            } else if (++m_windowMinAge >= kLookaheadFrames) {
                rescanWindow();
            }

            if (m_windowMin < m_gain) {
                // Desce suave ate o ganho do pico que esta chegando
                m_gain += (m_windowMin - m_gain) * kAttack;
            } else {
                // Volta ao normal em cerca de 150 ms
                m_gain = std::min(1.0f,
                        m_gain + (1.0f - m_gain) * kRelease + kRelease * 0.01f);
                m_gain = std::min(m_gain, m_windowMin);
            }

            CSAMPLE_GAIN gain = m_gain;
            // Trava final: nada sai acima do teto
            const CSAMPLE outPeak = std::max(std::abs(outLeft), std::abs(outRight));
            if (outPeak * gain > kCeiling) {
                gain = kCeiling / outPeak;
                m_gain = gain;
            }
            pBuffer[i] = outLeft * gain;
            pBuffer[i + 1] = outRight * gain;
        }
    }

    /// Verdadeiro enquanto o limitador esta segurando algum pico
    bool isLimiting() const {
        return m_gain < 0.999f;
    }

  private:
    static constexpr CSAMPLE kCeiling = 0.97f;
    // Chega a ~99 % do ganho alvo dentro da janela de antecipacao
    static constexpr CSAMPLE_GAIN kAttack = 5.0f / kLookaheadFrames;
    static constexpr CSAMPLE_GAIN kRelease = 1.0f / (0.15f * 44100.0f);

    void rescanWindow() {
        m_windowMin = 1.0f;
        m_windowMinAge = 0;
        // m_pos aponta para o valor mais antigo da janela
        for (std::size_t k = 0; k < kLookaheadFrames; ++k) {
            const std::size_t index = (m_pos + k) % kLookaheadFrames;
            if (m_needed[index] <= m_windowMin) {
                m_windowMin = m_needed[index];
                m_windowMinAge = kLookaheadFrames - 1 - k;
            }
        }
    }

    std::array<CSAMPLE, kLookaheadFrames * 2> m_delay{};
    std::array<CSAMPLE_GAIN, kLookaheadFrames> m_needed = filledNeeded();
    std::size_t m_pos = 0;
    CSAMPLE_GAIN m_windowMin = 1.0f;
    std::size_t m_windowMinAge = 0;
    CSAMPLE_GAIN m_gain = 1.0f;

    static constexpr std::array<CSAMPLE_GAIN, kLookaheadFrames> filledNeeded() {
        std::array<CSAMPLE_GAIN, kLookaheadFrames> values{};
        for (auto& value : values) {
            value = 1.0f;
        }
        return values;
    }
};

} // namespace mixxx
