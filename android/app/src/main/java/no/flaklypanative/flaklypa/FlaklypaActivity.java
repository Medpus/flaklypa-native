package no.flaklypanative.flaklypa;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.print.PrintAttributes;
import android.print.PrintManager;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.WindowInsets;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** Runs the game and bridges Android APIs that require Java: SAF file picking, printing, insets and keyboard height. */
public class FlaklypaActivity extends SDLActivity {
    private static final String TAG = "flaklypa";
    private static final int CHOOSE_FILES = 1001;
    private static final int CHOOSE_DIRECTORY = 1002;

    /* The game looks three directories down for a folder that holds the game directories. */
    private static final int MAX_DEPTH = 7;
    private static final int MAX_FILES = 20000;
    private static final int MAX_NAME = 80;

    private int fileCount;

    /** Null means no file picker was available; empty means the user cancelled. */
    private static native void finishChoice(String[] paths);

    private static native void setKeyboardHeight(int height);

    private static native void setSafeInsets(int left, int top, int right, int bottom);

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "flaklypa"};
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mBrokenLibraries)
            return;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O)
            mSurface.setDefaultFocusHighlightEnabled(false);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            /* The game shrinks and shifts its picture above the keyboard on Android 11+. */
            getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            getWindow().getDecorView().setOnApplyWindowInsetsListener((view, insets) -> {
                reportInsets(insets);
                return view.onApplyWindowInsets(insets);
            });
            getWindow().getDecorView().requestApplyInsets();
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus && !mBrokenLibraries && Build.VERSION.SDK_INT >= Build.VERSION_CODES.P)
            getWindow().getDecorView().requestApplyInsets();
    }

    private static void reportInsets(WindowInsets insets) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            Insets ime = insets.getInsets(WindowInsets.Type.ime());
            Insets cutout = insets.getInsets(WindowInsets.Type.displayCutout());
            Insets gestures = insets.getInsets(WindowInsets.Type.systemGestures());
            int left = Math.max(cutout.left, gestures.left);
            int right = Math.max(cutout.right, gestures.right);

            setKeyboardHeight(ime.bottom);
            setSafeInsets(left, cutout.top, right, cutout.bottom);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            DisplayCutout cutout = insets.getDisplayCutout();

            if (cutout != null) {
                setSafeInsets(cutout.getSafeInsetLeft(), cutout.getSafeInsetTop(), cutout.getSafeInsetRight(),
                    cutout.getSafeInsetBottom());
            } else {
                setSafeInsets(0, 0, 0, 0);
            }
        }
    }

    /** The decompiled game relies on static state, so the next launch needs a fresh process. */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        System.exit(0);
    }

    /** Called by the game. */
    public void chooseFiles() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);

        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        choose(intent, CHOOSE_FILES);
    }

    /** Called by the game. */
    public void chooseDirectory() {
        choose(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), CHOOSE_DIRECTORY);
    }

    private void choose(Intent intent, int request) {
        /* Seeking inside archives and disc images requires local files. */
        intent.putExtra(Intent.EXTRA_LOCAL_ONLY, true);
        runOnUiThread(() -> {
            try {
                startActivityForResult(intent, request);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No file picker available", e);
                finishChoice(null);
            }
        });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != CHOOSE_FILES && request != CHOOSE_DIRECTORY)
            return;
        if (result != Activity.RESULT_OK || data == null) {
            finishChoice(new String[0]);
            return;
        }
        new Thread(() -> finishChoice(layOut(request, data)), "choice").start();
    }

    /** Mirrors the chosen directory tree in cache where each file contains only its SAF document URI. */
    private String[] layOut(int request, Intent data) {
        File root = new File(getCacheDir(), "chosen");
        List<String> paths = new ArrayList<>();

        delete(root);
        fileCount = 0;
        try {
            if (request == CHOOSE_DIRECTORY) {
                Uri tree = data.getData();
                String id = DocumentsContract.getTreeDocumentId(tree);
                Uri document = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                File directory = new File(root, clean(findName(document, Document.COLUMN_DISPLAY_NAME)));

                addDirectory(tree, id, directory, 0);
                paths.add(directory.getPath());
            } else {
                for (Uri document : getDocuments(data))
                    paths.add(addDocument(document, root).getPath());
            }
        } catch (IOException | RuntimeException e) {
            Log.e(TAG, "Could not read selected documents", e);
            if (paths.isEmpty())
                paths.add(root.getPath());
        }
        return paths.toArray(new String[0]);
    }

    private static List<Uri> getDocuments(Intent data) {
        List<Uri> documents = new ArrayList<>();
        ClipData clip = data.getClipData();

        for (int i = 0; clip != null && i < clip.getItemCount(); i++)
            documents.add(clip.getItemAt(i).getUri());
        if (documents.isEmpty() && data.getData() != null)
            documents.add(data.getData());
        return documents;
    }

    /** Companion files such as BIN and CUE must end up in the same folder. */
    private File addDocument(Uri document, File root) throws IOException {
        String name = clean(findName(document, OpenableColumns.DISPLAY_NAME));
        File file = new File(new File(root, "1"), name);

        for (int i = 2; file.exists(); i++)
            file = new File(new File(root, String.valueOf(i)), name);
        write(file, document);
        return file;
    }

    private void addDirectory(Uri tree, String id, File directory, int depth) throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id);
        String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};

        if (!directory.isDirectory() && !directory.mkdirs())
            throw new IOException("Could not create " + directory);
        try (Cursor cursor = getContentResolver().query(children, columns, null, null, null)) {
            while (cursor != null && cursor.moveToNext() && fileCount < MAX_FILES) {
                String child = cursor.getString(0);
                File file = new File(directory, clean(cursor.getString(1)));

                if (!Document.MIME_TYPE_DIR.equals(cursor.getString(2)))
                    write(file, DocumentsContract.buildDocumentUriUsingTree(tree, child));
                else if (depth < MAX_DEPTH)
                    addDirectory(tree, child, file, depth + 1);
            }
        }
    }

    private void write(File file, Uri document) throws IOException {
        File directory = file.getParentFile();

        if (!directory.isDirectory() && !directory.mkdirs())
            throw new IOException("Could not create " + directory);
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(document.toString().getBytes(StandardCharsets.UTF_8));
        }
        fileCount++;
    }

    private String findName(Uri document, String column) {
        try (Cursor cursor = getContentResolver().query(document, new String[] {column}, null, null, null)) {
            return cursor != null && cursor.moveToFirst() ? cursor.getString(0) : null;
        }
    }

    /** Sanitizes a document name from an external provider while keeping its extension. */
    private static String clean(String name) {
        String cleaned = name == null ? "" : name.replaceAll("[/\\\\\\p{Cntrl}\\p{Cs}\\p{So}]", "_");

        if (cleaned.length() > MAX_NAME)
            cleaned = cleaned.substring(cleaned.length() - MAX_NAME);
        return cleaned.isEmpty() || cleaned.equals(".") || cleaned.equals("..") ? "_" : cleaned;
    }

    private static void delete(File file) {
        File[] files = file.listFiles();

        for (int i = 0; files != null && i < files.length; i++)
            delete(files[i]);
        file.delete();
    }

    /** Called by the game. */
    public void printFile(String path) {
        runOnUiThread(() -> {
            PrintManager manager = (PrintManager) getSystemService(PRINT_SERVICE);
            PrintAttributes attributes =
                new PrintAttributes.Builder().setMediaSize(PrintAttributes.MediaSize.ISO_A4).build();

            if (manager != null)
                manager.print(new File(path).getName(), new PdfAdapter(new File(path)), attributes);
        });
    }

    /** Called by the launcher on a background thread. Returns the Location header or null. */
    public String fetchRedirect(String target) {
        HttpURLConnection connection = null;

        try {
            connection = (HttpURLConnection) new URL(target).openConnection();
            connection.setRequestMethod("HEAD");
            connection.setInstanceFollowRedirects(false);
            connection.setConnectTimeout(4000);
            connection.setReadTimeout(4000);
            connection.setRequestProperty("User-Agent", "flaklypa-native");
            return connection.getHeaderField("Location");
        } catch (IOException | RuntimeException e) {
            return null;
        } finally {
            if (connection != null)
                connection.disconnect();
        }
    }
}
