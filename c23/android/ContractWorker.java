package dev.exact.c23;

/**
 * An Application can supply local data operations used by its Contract.
 * Invocations run synchronously on the UI thread. Return JSON or null on
 * failure. The arguments are an ordered JSON array. Do not reenter the
 * Activity or block on a network request while a render is in progress.
 */
public interface ContractWorker {
    String invoke(String operation, String arguments, boolean mutation);
}
