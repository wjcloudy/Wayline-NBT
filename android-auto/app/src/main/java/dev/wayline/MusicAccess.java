package dev.wayline;

import android.service.notification.NotificationListenerService;

/**
 * Android's MediaSessionManager requires this enabled component for access
 * to other apps' playback sessions. No notification callback or query is used.
 * Notification delivery categories are disabled in the app manifest.
 */
public final class MusicAccess extends NotificationListenerService {}
