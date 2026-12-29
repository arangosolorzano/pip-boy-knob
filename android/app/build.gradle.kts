// Builds the app without the Android SDK: it compiles against the open source classes of Android that Robolectric
// publishes, and packs with aapt2, d8 and apksig, all from Maven. Nothing to install but a JDK 21.
//   gradle test    the tests
//   gradle apk     build/knob-manager.apk, signed with the key in ~/.pipboy-build/android/signing (made the first time)
//   gradle bundle  build/knob-manager.aab, the same app for Google Play
import java.math.BigInteger
import java.security.SecureRandom
import java.util.zip.CRC32
import java.util.zip.ZipEntry
import java.util.zip.ZipFile
import java.util.zip.ZipOutputStream

plugins { kotlin("jvm") version "2.5.0" }

// Out of the project, which may be in a synchronised folder: PIPBOY_BUILD=C:/somewhere
System.getenv("PIPBOY_BUILD")?.let { layout.buildDirectory = file(it) }

kotlin {
    jvmToolchain(21)
    compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 }
}
java { targetCompatibility = JavaVersion.VERSION_17; sourceCompatibility = JavaVersion.VERSION_17 }

val androidAll = "org.robolectric:android-all:16-robolectric-13921718"
val system = org.gradle.internal.os.OperatingSystem.current()
val aapt2 = configurations.create("aapt2")
val d8 = configurations.create("d8")
val apksig = configurations.create("apksig")
val android = configurations.create("android")
val bundletool = configurations.create("bundletool")
val testAars = configurations.create("testAars") { isTransitive = false } // Robolectric needs them; the app does not
val testJars = tasks.register("testJars") {
    val target = layout.buildDirectory.dir("test-jars")
    inputs.files(testAars)
    outputs.dir(target)
    doLast {
        for (aar in testAars) copy {
            from(zipTree(aar)) { include("classes.jar") }
            rename { aar.nameWithoutExtension + ".jar" }
            into(target)
        }
    }
}
dependencies {
    compileOnly(androidAll)
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.18.1")
    testImplementation(androidAll)
    testAars("androidx.test:monitor:1.8.0@aar")
    testAars("androidx.tracing:tracing:1.3.0@aar")
    testRuntimeOnly(fileTree(testJars.map { it.outputs.files.singleFile }) { builtBy(testJars) })
    android(androidAll)
    aapt2("com.android.tools.build:aapt2:9.5.3-16666295:" + if (system.isWindows) "windows" else if (system.isMacOsX) "osx" else "linux")
    d8("com.android.tools:r8:9.5.39")
    apksig("com.android.tools.build:apksig:9.5.3")
    bundletool("com.android.tools.build:bundletool:1.18.3")
}

tasks.test {
    maxParallelForks = 2
    maxHeapSize = "1500m"
    systemProperty("shots", layout.buildDirectory.dir("shots").get().asFile.path)
    testLogging { exceptionFormat = org.gradle.api.tasks.testing.logging.TestExceptionFormat.FULL }
}

val minApi = "26"
val out = layout.buildDirectory
val main = layout.projectDirectory.dir("src/main")

val unpackAapt2 = tasks.register<Copy>("unpackAapt2") {
    from({ aapt2.map(::zipTree) })
    into(out.dir("aapt2"))
}

// Resources and manifest, and the R class that names them.
abstract class Resources : DefaultTask() {
    @get:Inject abstract val exec: ExecOperations
    @get:InputDirectory abstract val tool: DirectoryProperty
    @get:InputDirectory abstract val res: DirectoryProperty
    @get:InputFile abstract val manifest: RegularFileProperty
    @get:Classpath abstract val framework: ConfigurableFileCollection
    @get:Internal abstract val work: DirectoryProperty
    @get:OutputFile abstract val packed: RegularFileProperty
    @get:OutputFile abstract val packedForPlay: RegularFileProperty
    @get:OutputDirectory abstract val java: DirectoryProperty

    @TaskAction fun run() {
        val aapt2 = tool.get().asFile.listFiles()!!.first { it.name.startsWith("aapt2") }.path
        val compiled = work.get().file("res.zip").asFile.also { it.parentFile.mkdirs() }
        exec.exec { commandLine(aapt2, "compile", "--dir", res.get().asFile.path, "-o", compiled.path) }
        exec.exec {
            commandLine(aapt2, "link", "-I", framework.singleFile.path, "--manifest", manifest.get().asFile.path,
                "--java", java.get().asFile.path, "-o", packed.get().asFile.path, compiled.path)
        }
        exec.exec {
            commandLine(aapt2, "link", "--proto-format", "-I", framework.singleFile.path, "--manifest", manifest.get().asFile.path,
                "-o", packedForPlay.get().asFile.path, compiled.path)
        }
    }
}
val appResources = tasks.register<Resources>("androidResources") {
    dependsOn(unpackAapt2)
    tool = out.dir("aapt2")
    res = main.dir("res")
    manifest = main.file("AndroidManifest.xml")
    framework.from(android)
    work = out.dir("res-work")
    packed = out.file("resources.apk")
    packedForPlay = out.file("resources-play.apk")
    java = out.dir("r-java")
}
sourceSets.main { java.srcDir(appResources.flatMap { it.java }) }

// So that the tests start the real activity and services, with their manifest and resources.
tasks.processTestResources {
    val apk = appResources.flatMap { it.packed }
    val manifest = main.file("AndroidManifest.xml").asFile.path
    inputs.file(apk)
    doLast {
        destinationDir.resolve("com/android/tools/test_config.properties").apply { parentFile.mkdirs() }.writeText(
            listOf("android_merged_manifest" to manifest, "android_resource_apk" to apk.get().asFile.path, "android_custom_package" to "app.knobmanager")
                .joinToString("\n") { (k, v) -> "$k=" + v.replace('\\', '/') },
        )
    }
}

val dex = tasks.register<JavaExec>("dex") {
    val target = out.dir("dex")
    val code = tasks.jar.flatMap { it.archiveFile }
    inputs.files(code, configurations.runtimeClasspath)
    outputs.dir(target)
    classpath = d8
    mainClass = "com.android.tools.r8.D8"
    maxHeapSize = "1500m"
    doFirst {
        target.get().asFile.deleteRecursively()
        target.get().asFile.mkdirs()
        args = listOf("--release", "--min-api", minApi, "--lib", System.getProperty("java.home"), "--lib", android.singleFile.path, "--output", target.get().asFile.path,
            code.get().asFile.path) + configurations.runtimeClasspath.get().map { it.path }
    }
}

val unsigned = tasks.register("unsignedApk") {
    val from = appResources.flatMap { it.packed }
    val classes = out.dir("dex")
    val target = out.file("unsigned.apk")
    dependsOn(dex)
    inputs.files(from, classes)
    outputs.file(target)
    doLast {
        ZipOutputStream(target.get().asFile.outputStream()).use { zip ->
            ZipFile(from.get().asFile).use { r ->
                for (e in r.entries()) {
                    val data = r.getInputStream(e).readBytes()
                    // Android reads this one straight from the file: it must not be compressed.
                    val entry = ZipEntry(e.name)
                    if (e.name == "resources.arsc") {
                        entry.method = ZipEntry.STORED
                        entry.size = data.size.toLong()
                        entry.crc = CRC32().apply { update(data) }.value
                    }
                    zip.putNextEntry(entry)
                    zip.write(data)
                }
            }
            for (f in classes.get().asFile.listFiles()!!.filter { it.name.endsWith(".dex") }.sorted()) {
                zip.putNextEntry(ZipEntry(f.name))
                zip.write(f.readBytes())
            }
        }
    }
}

// An update installs over the app only if it carries the same signature: keep a copy of this folder.
val signing = file(System.getenv("PIPBOY_SIGNING") ?: "${System.getProperty("user.home")}/.pipboy-build/android/signing")
val signingKey = tasks.register<Exec>("signingKey") {
    val store = signing.resolve("app.p12")
    val word = signing.resolve("password.txt")
    onlyIf { !store.exists() }
    doFirst {
        signing.mkdirs()
        if (!word.exists()) word.writeText(BigInteger(130, SecureRandom()).toString(32))
    }
    commandLine("${System.getProperty("java.home")}/bin/keytool", "-genkeypair", "-keystore", store.path, "-storetype", "PKCS12",
        "-storepass:file", word.path, "-alias", "app", "-keyalg", "RSA", "-keysize", "3072", "-validity", "10950",
        "-dname", "CN=Pip-Boy Knob")
}

tasks.register<JavaExec>("apk") {
    dependsOn(unsigned, signingKey)
    val target = out.file("knob-manager.apk")
    inputs.files(unsigned)
    outputs.file(target)
    classpath = apksig
    // One Java file run as it is: apksig has no command line of its own.
    mainClass = "com.sun.tools.javac.launcher.Main"
    jvmArgs("--add-modules", "jdk.compiler", "--add-exports", "jdk.compiler/com.sun.tools.javac.launcher=ALL-UNNAMED")
    doFirst {
        args(layout.projectDirectory.file("sign/Sign.java").asFile.path, signing.resolve("app.p12").path,
            signing.resolve("password.txt").path, unsigned.get().outputs.files.singleFile.path, target.get().asFile.path)
    }
}

// Google Play takes a bundle: the same contents in other folders, from which it makes the APK of each phone.
val module = tasks.register<Zip>("playModule") {
    dependsOn(dex)
    destinationDirectory = out
    archiveFileName = "base.zip"
    from(appResources.flatMap { it.packedForPlay }.map { zipTree(it) }) {
        eachFile { if (path == "AndroidManifest.xml") path = "manifest/AndroidManifest.xml" }
        includeEmptyDirs = false
    }
    from(out.dir("dex")) { into("dex") }
}
val unsignedBundle = tasks.register<JavaExec>("unsignedBundle") {
    val from = module.flatMap { it.archiveFile }
    val target = out.file("unsigned.aab")
    inputs.file(from)
    outputs.file(target)
    classpath = bundletool
    mainClass = "com.android.tools.build.bundletool.BundleToolMain"
    doFirst { args = listOf("build-bundle", "--modules=${from.get().asFile.path}", "--output=${target.get().asFile.path}", "--overwrite") }
}
tasks.register<Exec>("bundle") {
    dependsOn(unsignedBundle, signingKey)
    val target = out.file("knob-manager.aab")
    inputs.file(out.file("unsigned.aab"))
    outputs.file(target)
    commandLine("${System.getProperty("java.home")}/bin/jarsigner", "-keystore", signing.resolve("app.p12").path, "-storepass:file",
        signing.resolve("password.txt").path, "-signedjar", target.get().asFile.path, out.file("unsigned.aab").get().asFile.path, "app")
}
