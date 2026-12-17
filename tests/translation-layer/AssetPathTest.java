// SPDX-License-Identifier: GPL-2.0-or-later
package android.content.res;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

public final class AssetPathTest {
    public static void main(String[] args) throws Exception {
        File apk = File.createTempFile("asset-path", ".apk");
        try {
            try (ZipOutputStream out = new ZipOutputStream(new FileOutputStream(apk))) {
                out.putNextEntry(new ZipEntry("resources.arsc"));
                out.write(new byte[] {2, 0, 12, 0, 12, 0, 0, 0, 0, 0, 0, 0});
                out.putNextEntry(new ZipEntry("assets/test"));
                out.write(42);
                out.putNextEntry(new ZipEntry("res/raw/test"));
                out.write(17);
            }
            try (AssetManager guest = new AssetManager(); AssetManager app = new AssetManager()) {
                Resources a = new Resources(app);
                Resources b = new Resources(guest);
                assert a.table(0x7f010001) == b.table(0x7f010001);
                int cookie = guest.addAssetPath(apk.getPath());
                assert cookie > 0 && guest.addAssetPath(apk.getPath()) == cookie;
                assert guest.addAssetPath(apk.getPath() + ".missing") == 0;
                assert a.table(0x7f010001) != b.table(0x7f010001);
                assert a.table(0x01010001) == b.table(0x01010001);
                try (InputStream in = guest.open("test")) { assert in.read() == 42; }
                assert b.huskFile("res/raw/test", 0x7f010001)[0] == 17;
                assert app.huskFile("res/raw/test") == null;
            }
        } finally {
            apk.delete();
        }
        System.out.println("PASS: isolated asset paths");
    }
}
