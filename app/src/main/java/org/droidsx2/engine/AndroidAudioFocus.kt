package org.droidsx2.engine

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.os.Handler
import android.os.Looper

/**
 * Pede o foco de áudio enquanto há um jogo na tela, como o PpssppActivity faz no PPSSPP.
 * Todos os métodos e callbacks rodam na thread principal.
 */
internal class AndroidAudioFocus(
    context: Context,
    private val isWindowFocused: () -> Boolean
) {
    private val audioManager = context.getSystemService(AudioManager::class.java)
    private var requested = false
    private var pausedByFocus = false

    private val listener = AudioManager.OnAudioFocusChangeListener { change ->
        // Após uma perda permanente o sistema tira o app da pilha; pedir de novo depois.
        if (change == AudioManager.AUDIOFOCUS_LOSS) requested = false
        val action = AndroidSessionPolicy.onAudioFocusChange(
            lostTransiently = change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT,
            gained = change == AudioManager.AUDIOFOCUS_GAIN,
            pausedByFocus = pausedByFocus,
            windowFocused = isWindowFocused()
        )
        when (action) {
            AndroidSessionPolicy.FocusAction.PAUSE -> {
                pausedByFocus = true
                NativeSession.pause()
            }
            AndroidSessionPolicy.FocusAction.RESUME -> {
                pausedByFocus = false
                NativeSession.resume()
            }
            AndroidSessionPolicy.FocusAction.NONE -> Unit
        }
    }

    private val request = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
        .setAudioAttributes(
            AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                .build()
        )
        .setOnAudioFocusChangeListener(listener, Handler(Looper.getMainLooper()))
        .build()

    fun acquire() {
        if (requested) return
        requested = audioManager?.requestAudioFocus(request) ==
            AudioManager.AUDIOFOCUS_REQUEST_GRANTED
    }

    fun release() {
        pausedByFocus = false
        if (!requested) return
        audioManager?.abandonAudioFocusRequest(request)
        requested = false
    }
}
