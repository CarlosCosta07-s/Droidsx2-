package org.droidsx2.engine

/** Decisões de apresentação e áudio de uma sessão, separadas do Android para teste. */
internal object AndroidSessionPolicy {
    private const val FRAME_RATE_CHANGE_EPSILON_HZ = 0.05f

    enum class FocusAction { PAUSE, RESUME, NONE }

    /**
     * Só uma perda temporária (ligação, assistente) pausa a VM. Numa perda permanente o
     * jogo continua: não há botão de retomar e a sessão ficaria presa na pausa.
     */
    fun onAudioFocusChange(
        lostTransiently: Boolean,
        gained: Boolean,
        pausedByFocus: Boolean,
        windowFocused: Boolean
    ): FocusAction = when {
        lostTransiently -> FocusAction.PAUSE
        gained && pausedByFocus && windowFocused -> FocusAction.RESUME
        else -> FocusAction.NONE
    }

    /** Cadência a pedir à tela (NTSC ~59,94 / PAL 50), ou null enquanto a VM não informa. */
    fun frameRateToRequest(nominalRate: Float, requestedRate: Float): Float? {
        if (!nominalRate.isFinite() || nominalRate <= 1f) return null
        val requestedRateKnown = requestedRate.isFinite() && requestedRate > 1f
        if (requestedRateKnown &&
            kotlin.math.abs(nominalRate - requestedRate) <= FRAME_RATE_CHANGE_EPSILON_HZ
        ) {
            return null
        }
        return nominalRate
    }
}
