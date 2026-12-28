package no.flaklypanative.flaklypa;

import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.print.PageRange;
import android.print.PrintAttributes;
import android.print.PrintDocumentAdapter;
import android.print.PrintDocumentInfo;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

/** Hands a finished single-page PDF file to the Android print framework. */
class PdfAdapter extends PrintDocumentAdapter {
    private final File file;

    PdfAdapter(File file) {
        this.file = file;
    }

    @Override
    public void onLayout(PrintAttributes before, PrintAttributes after, CancellationSignal signal,
        LayoutResultCallback callback, Bundle extras) {
        if (signal.isCanceled()) {
            callback.onLayoutCancelled();
            return;
        }
        callback.onLayoutFinished(new PrintDocumentInfo.Builder(file.getName())
            .setContentType(PrintDocumentInfo.CONTENT_TYPE_DOCUMENT).setPageCount(1).build(), false);
    }

    @Override
    public void onWrite(PageRange[] pages, ParcelFileDescriptor destination, CancellationSignal signal,
        WriteResultCallback callback) {
        byte[] buffer = new byte[65536];

        try (FileInputStream in = new FileInputStream(file);
                FileOutputStream out = new FileOutputStream(destination.getFileDescriptor())) {
            for (int size = in.read(buffer); size > 0; size = in.read(buffer)) {
                if (signal.isCanceled()) {
                    callback.onWriteCancelled();
                    return;
                }
                out.write(buffer, 0, size);
            }
            callback.onWriteFinished(new PageRange[] {PageRange.ALL_PAGES});
        } catch (IOException e) {
            callback.onWriteFailed(e.getMessage());
        }
    }
}
