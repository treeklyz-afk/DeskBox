-keep class com.deskbox.app.NativeBridge { *; }
-keepclasseswithmembernames class * {
    native <methods>;
}
-keep class org.apache.commons.compress.** { *; }
-keep class org.tukaani.xz.** { *; }
