package org.droidsx2.ui.intro

import kotlin.math.pow

/**
 * Linha do tempo (em segundos) compartilhada entre a animação e o áudio, para
 * que o acorde, a varredura e o "golpe" final caiam exatamente no logotipo.
 */
internal object IntroTimeline {
    const val SPARK = 0.25f       // faísca azul no escuro
    const val TAGLINE_IN = 0.7f   // frase de homenagem entra
    const val TAGLINE_OUT = 3.1f
    const val SCENE = 2.7f        // as torres começam a subir
    const val SWEEP_START = 4.8f  // varredura de luz antes do logotipo
    const val LOGO = 6.6f         // clarão + wordmark
    const val FADE_OUT = 9.9f
    const val END = 10.6f
}

internal fun smooth(a: Float, b: Float, x: Float): Float {
    val t = ((x - a) / (b - a)).coerceIn(0f, 1f)
    return t * t * (3f - 2f * t)
}

internal fun easeOutCubic(x: Float): Float {
    val t = x.coerceIn(0f, 1f)
    return 1f - (1f - t).pow(3)
}
