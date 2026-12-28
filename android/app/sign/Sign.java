import com.android.apksig.ApkSigner;
import com.android.apksig.ApkVerifier;
import java.io.File;
import java.io.FileInputStream;
import java.nio.file.Files;
import java.security.KeyStore;
import java.security.PrivateKey;
import java.security.cert.X509Certificate;
import java.util.List;

/** key store, file with its password, unsigned APK, signed APK. */
class Sign {
    public static void main(String[] a) throws Exception {
        char[] word = Files.readString(new File(a[1]).toPath()).trim().toCharArray();
        KeyStore keys = KeyStore.getInstance("PKCS12");
        try (FileInputStream in = new FileInputStream(a[0])) { keys.load(in, word); }
        ApkSigner.SignerConfig who = new ApkSigner.SignerConfig.Builder("APP", (PrivateKey) keys.getKey("app", word),
                List.of((X509Certificate) keys.getCertificate("app"))).build();
        File target = new File(a[3]);
        new ApkSigner.Builder(List.of(who)).setInputApk(new File(a[2])).setOutputApk(target)
                .setV1SigningEnabled(false).setV2SigningEnabled(true).setV3SigningEnabled(true).build().sign();
        ApkVerifier.Result r = new ApkVerifier.Builder(target).build().verify();
        if (!r.isVerified()) throw new IllegalStateException("signature: " + r.getErrors());
        System.out.println("signed " + target + " " + target.length() + " bytes");
    }
}
