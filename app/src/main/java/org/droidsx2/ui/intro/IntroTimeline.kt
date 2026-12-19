package org.droidsx2.ui.intro

import kotlin.math.pow

/**
 * Linha do tempo (em segundos) compartilhada entre a animação e o áudio, para
 * que as notas dos símbolos, a varredura e o "golpe" final caiam juntos com a imagem.
 *
 * 1. Tela de texto: quadrado, triângulo, X e círculo aparecem e acendem um a um.
 * 2. As torres surgem e os símbolos decolam, voando pela cena.
 * 3. Os símbolos convergem e formam a marca; clarão e wordmark.
 */
internal object IntroTimeline {
    /** Quando cada símbolo acende: quadrado, triângulo, X, círculo. */
    val SYMBOL_LIGHT = floatArrayOf(1.2f, 1.9f, 2.6f, 3.3f)

    const val TAGLINE_IN = 0.6f    // frase de homenagem entra
    const val TAGLINE_OUT = 5.0f
    const val SCENE = 4.2f         // as torres começam a subir
    const val LAUNCH = 4.7f        // o primeiro símbolo decola
    const val LAUNCH_STAGGER = 0.14f
    const val FLIGHT = 3.2f        // duração do voo de cada símbolo
    const val SWEEP_START = 6.4f   // varredura de luz antes da marca
    const val LOGO = 8.4f          // clarão + wordmark
    const val FADE_OUT = 11.4f
    const val END = 12.2f
}

internal fun smooth(a: Float, b: Float, x: Float): Float {
    val t = ((x - a) / (b - a)).coerceIn(0f, 1f)
    return t * t * (3f - 2f * t)
}

internal fun easeOutCubic(x: Float): Float {
    val t = x.coerceIn(0f, 1f)
    return 1f - (1f - t).pow(3)
}
