package no.flaklyparecomp.flaklypa;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.print.PrintAttributes;
import android.print.PrintManager;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.WindowInsets;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** Runs the game, and gives it what Android only offers to Java: choosing files, printing and the keyboard. */
public class FlaklypaActivity extends SDLActivity {
    private static final String TAG = "flaklypa";
    private static final int CHOOSE_FILES = 1001;
    private static final int CHOOSE_DIRECTORY = 1002;

    /* The game looks three directories down for one that has the directories of the game. */
    private static final int MAX_DEPTH = 7;
    private static final int MAX_FILES = 20000;
    private static final int MAX_NAME = 80;

    private int fileCount;

    /** A null list means that the files could not be chosen, and an empty one that the user changed their mind. */
    private static native void finishChoice(String[] paths);

    private static native void setKeyboardHeight(int height);

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "flaklypa"};
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mBrokenLibraries)
            return;
        /* Gamepads move the focus of the system, which would put a frame around the picture. */
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O)
            mSurface.setDefaultFocusHighlightEnabled(false);
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
            return;
        /* The game makes room for the keyboard itself. Older systems move the whole picture instead. */
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
        getWindow().getDecorView().setOnApplyWindowInsetsListener((view, insets) -> {
            setKeyboardHeight(insets.getInsets(WindowInsets.Type.ime()).bottom);
            return view.onApplyWindowInsets(insets);
        });
    }

    /** The game is made to run once, so the next start needs a new process. */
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
        /* The game jumps around in the files, which must be on the tablet for that. */
        intent.putExtra(Intent.EXTRA_LOCAL_ONLY, true);
        runOnUiThread(() -> {
            try {
                startActivityForResult(intent, request);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No program to choose files with", e);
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

    /** Makes a copy of what was chosen where each file only holds the address of the document. */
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
            /* The program that has the files can fail in any way. The game tells that it did not find what it needs. */
            Log.e(TAG, "Could not read what was chosen", e);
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

    /** Files that belong together, such as BIN and CUE, must end up next to each other. */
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

    /** The name comes from another program and must stay inside the directory. The end of it tells the type. */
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
}
