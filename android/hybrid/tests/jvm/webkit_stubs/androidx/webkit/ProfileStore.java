package androidx.webkit;

import java.util.TreeMap;

public class ProfileStore {
    public static final TreeMap<String, Profile> profiles = new TreeMap<>();
    public static ProfileStore getInstance() { return new ProfileStore(); }
    public Profile getOrCreateProfile(String name) { return profiles.computeIfAbsent(name, Profile::new); }
    public Profile getProfile(String name) { return profiles.get(name); }
}
