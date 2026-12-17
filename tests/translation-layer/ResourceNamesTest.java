// SPDX-License-Identifier: GPL-2.0-or-later
package android.content.res;

import java.util.zip.ZipFile;

public final class ResourceNamesTest {
    public static void main(String[] args) throws Exception {
        try (ZipFile apk = new ZipFile(args[0])) {
            byte[] bytes = apk.getInputStream(apk.getEntry("resources.arsc")).readAllBytes();
            ResTable t = new ResTable(bytes);
            ResTable.Package p = t.packages.get(0);
            assert p.names.isEmpty();
            int height = t.identifier("android", "dimen", "status_bar_height");
            assert height != 0 && "dimen".equals(t.typeName(height));
            assert p.names.size() == 1 && p.names.containsKey("dimen");
            int style = t.identifier("android", "style", "Theme.Material");
            assert style != 0 && style == t.identifier("android", "style", "Theme_Material");
            assert t.identifier("android", "dimen", "Theme.Material") == 0;
            assert t.identifier("android", "missing", "status_bar_height") == 0;
            assert p.names.size() == 2;
            t.merge(new ResTable(bytes));
            assert p.names.isEmpty();
            assert t.identifier("android", "dimen", "status_bar_height") == height;
            System.out.println("Resource names, aliases and merge passed");
        }
    }
}
