package com.google.android.gms.tasks

/** A task that is over when it is made. */
class Task<T>(private val outcome: Result<T>) {
    val result: T get() = outcome.getOrThrow()
    val exception: Exception? get() = outcome.exceptionOrNull() as Exception?
    fun addOnCompleteListener(listener: (Task<T>) -> Unit) = apply { listener(this) }
}
