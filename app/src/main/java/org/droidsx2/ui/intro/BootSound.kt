package org.droidsx2.ui.intro

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.pow
import kotlin.math.sin
import kotlin.random.Random

/**
 * Trilha original da abertura, sintetizada em tempo de execução: um acorde
 * ambiente que cresce no escuro, uma varredura de luz e um sino cristalino que
 * cai junto com o logotipo. Nenhum arquivo de áudio é distribuído.
 */
object BootSound {
    private const val SAMPLE_RATE = 22_050

    class Handle internal constructor() {
        private val lock = Any()
        private var track: AudioTrack? = null
        private var playRequested = false
        private var stopped = false

        internal fun attach(newTrack: AudioTrack) {
            synchronized(lock) {
                if (stopped) {
                    newTrack.release()
                    return
                }
                track = newTrack
                if (playRequested) newTrack.play()
            }
        }

        /** Começa a tocar assim que o áudio estiver pronto (ou imediatamente, se já estiver). */
        fun play() {
            synchronized(lock) {
                if (stopped) return
                playRequested = true
                track?.play()
            }
        }

        fun stop() {
            synchronized(lock) {
                stopped = true
                track?.let {
                    runCatching { it.stop() }
                    it.release()
                }
                track = null
            }
        }
    }

    /** Gera o áudio em uma thread própria e chama [onReady] quando puder tocar. */
    fun prepare(onReady: () -> Unit): Handle {
        val handle = Handle()
        Thread({
            runCatching {
                val pcm = render()
                val track = AudioTrack.Builder()
                    .setAudioAttributes(
                        AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                            .build()
                    )
                    .setAudioFormat(
                        AudioFormat.Builder()
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .setSampleRate(SAMPLE_RATE)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                            .build()
                    )
                    .setBufferSizeInBytes(pcm.size * 2)
                    .setTransferMode(AudioTrack.MODE_STATIC)
                    .build()
                track.write(pcm, 0, pcm.size)
                handle.attach(track)
            }
            onReady()
        }, "Droidsx2-BootSound").apply { isDaemon = true }.start()
        return handle
    }

    private fun render(): ShortArray {
        val sr = SAMPLE_RATE.toFloat()
        val n = (SAMPLE_RATE * IntroTimeline.END).toInt()
        val mix = FloatArray(n)
        val twoPi = 2.0 * PI
        val rnd = Random(2000)

        // 0. Uma nota cristalina para cada símbolo que acende (quadrado, triângulo, X, círculo).
        run {
            val pings = doubleArrayOf(587.33, 739.99, 880.0, 1108.73)
            for (k in pings.indices) {
                val start = (IntroTimeline.SYMBOL_LIGHT[k] * SAMPLE_RATE).toInt()
                val end = minOf(n, start + SAMPLE_RATE * 2)
                for (i in start until end) {
                    val tt = (i - start) / sr
                    val env = (1f - exp(-tt * 900f)) * exp(-tt / 0.55f)
                    val tone = sin(twoPi * pings[k] * tt) +
                        0.35 * sin(twoPi * pings[k] * 2.0 * tt) * exp(-tt / 0.25f)
                    mix[i] += (tone * 0.34 * env).toFloat()
                }
            }
        }

        // 1. Sub grave: o "chão" do vazio.
        run {
            var ph = 0.0
            val dph = twoPi * 36.71 / SAMPLE_RATE
            for (i in 0 until n) {
                val t = i / sr
                val env = smooth(0.3f, 3.0f, t) * (1f - smooth(8.6f, 9.9f, t))
                mix[i] += (sin(ph) * 0.40 * env).toFloat()
                ph += dph
            }
        }

        // 2. Pad: acorde de ré com nona (D, A, D, F#, A, C#, F#), com pares
        //    levemente desafinados e tremolo lento para dar movimento.
        val notes = doubleArrayOf(73.42, 146.83, 220.0, 293.66, 369.99, 440.0, 554.37, 739.99)
        val amps = floatArrayOf(0.30f, 0.26f, 0.22f, 0.20f, 0.15f, 0.12f, 0.07f, 0.05f)
        for (k in notes.indices) {
            for (detune in doubleArrayOf(-0.7, 0.7)) {
                var ph = rnd.nextDouble() * twoPi
                var lfo = rnd.nextDouble() * twoPi
                val dph = twoPi * (notes[k] + detune) / SAMPLE_RATE
                val dlfo = twoPi * (0.14 + 0.06 * k) / SAMPLE_RATE
                for (i in 0 until n) {
                    val t = i / sr
                    val env = smooth(1.4f, 5.0f, t) * (1f - smooth(8.4f, 9.9f, t))
                    val trem = 0.75f + 0.25f * sin(lfo).toFloat()
                    mix[i] += (sin(ph) * amps[k] * 0.5 * env * trem).toFloat()
                    ph += dph
                    lfo += dlfo
                }
            }
        }

        // 3. Varredura de luz subindo até o logotipo.
        run {
            var ph = 0.0
            val t0 = IntroTimeline.SWEEP_START
            val t1 = IntroTimeline.LOGO
            for (i in 0 until n) {
                val t = i / sr
                if (t < t0 || t > t1) continue
                val u = (t - t0) / (t1 - t0)
                val f = 180.0 * (2400.0 / 180.0).pow(u.toDouble())
                val env = sin(PI * u).pow(1.5).toFloat()
                mix[i] += (sin(ph) * 0.16 * env).toFloat()
                ph += twoPi * f / SAMPLE_RATE
            }
        }

        // 4. Sopro de ar crescente (ruído filtrado) durante a travessia das torres.
        run {
            var y = 0f
            for (i in 0 until n) {
                val t = i / sr
                if (t < IntroTimeline.SCENE || t > IntroTimeline.LOGO + 0.9f) continue
                val u = smooth(IntroTimeline.SCENE, IntroTimeline.LOGO, t)
                val a = 0.02f + 0.22f * u * u
                y += a * ((rnd.nextFloat() * 2f - 1f) - y)
                val env = u * u * (1f - smooth(IntroTimeline.LOGO, IntroTimeline.LOGO + 0.9f, t))
                mix[i] += y * 0.55f * env
            }
        }

        // 5. Golpe de logotipo: estrondo grave + sino cristalino.
        run {
            val start = (IntroTimeline.LOGO * SAMPLE_RATE).toInt()
            // partials: frequência, amplitude, constante de decaimento (s)
            val bell = arrayOf(
                doubleArrayOf(293.66, 0.40, 3.2),
                doubleArrayOf(587.33, 0.50, 2.6),
                doubleArrayOf(880.00, 0.34, 2.2),
                doubleArrayOf(1174.66, 0.28, 1.8),
                doubleArrayOf(1479.98, 0.16, 1.5),
                doubleArrayOf(1760.00, 0.14, 1.3),
                doubleArrayOf(2349.32, 0.07, 1.0)
            )
            for (i in start until n) {
                val tt = (i - start) / sr
                val attack = 1f - exp(-tt * 600f)
                var s = 0f
                for (p in bell) {
                    s += (sin(twoPi * p[0] * tt) * p[1] * exp(-tt / p[2]).toFloat()).toFloat()
                }
                val boom = (sin(twoPi * 55.0 * tt) * 0.5 * exp(-tt / 1.6f)).toFloat()
                mix[i] += (s * 0.55f + boom) * attack
            }
        }

        // 6. Reverberação simples: três filtros comb em paralelo.
        val wet = FloatArray(n)
        val delays = intArrayOf(
            (0.173 * SAMPLE_RATE).toInt(),
            (0.263 * SAMPLE_RATE).toInt(),
            (0.397 * SAMPLE_RATE).toInt()
        )
        val feedback = floatArrayOf(0.55f, 0.50f, 0.45f)
        for (d in delays.indices) {
            val delay = delays[d]
            val y = FloatArray(n)
            for (i in 0 until n) {
                y[i] = mix[i] + if (i >= delay) y[i - delay] * feedback[d] else 0f
            }
            for (i in 0 until n) wet[i] += y[i] / 3f
        }

        // 7. Mistura final, normalização e fade de saída.
        var peak = 0.0001f
        for (i in 0 until n) {
            mix[i] = mix[i] * 0.65f + wet[i] * 0.45f
            val a = kotlin.math.abs(mix[i])
            if (a > peak) peak = a
        }
        val gain = 0.85f / peak
        val pcm = ShortArray(n)
        for (i in 0 until n) {
            val t = i / sr
            val fade = 1f - smooth(IntroTimeline.END - 0.6f, IntroTimeline.END, t)
            pcm[i] = (mix[i] * gain * fade * Short.MAX_VALUE).toInt()
                .coerceIn(Short.MIN_VALUE.toInt(), Short.MAX_VALUE.toInt()).toShort()
        }
        return pcm
    }
}
