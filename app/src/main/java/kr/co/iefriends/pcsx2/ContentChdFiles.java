package kr.co.iefriends.pcsx2;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;

import org.droidsx2.engine.ChdSiblingPolicy;

import java.util.ArrayList;
import java.util.List;

/**
 * Lists CHD parent candidates only in the exact folder granted by the player.
 * The native CHD reader validates parent hashes before using any returned file.
 */
final class ContentChdFiles {
    private static final String TAG = "Droidsx2ChdFiles";
    private static final int MAX_DIRECTORY_ENTRIES = 4096;
    private static final String[] PROJECTION = {
        Document.COLUMN_DOCUMENT_ID,
        Document.COLUMN_DISPLAY_NAME,
        Document.COLUMN_MIME_TYPE
    };

    private ContentChdFiles() {}

    static String[] findSiblings(ContentResolver resolver, Uri treeUri, Uri selectedFileUri) {
        if (resolver == null || treeUri == null || selectedFileUri == null ||
                !DocumentsContract.isTreeUri(treeUri) ||
                !"content".equalsIgnoreCase(treeUri.getScheme()) ||
                !"content".equalsIgnoreCase(selectedFileUri.getScheme()) ||
                treeUri.getAuthority() == null ||
                !treeUri.getAuthority().equals(selectedFileUri.getAuthority())) {
            return new String[0];
        }

        try {
            String treeId = DocumentsContract.getTreeDocumentId(treeUri);
            String selectedId = DocumentsContract.getDocumentId(selectedFileUri);
            if (treeId == null || treeId.isEmpty() || selectedId == null || selectedId.isEmpty() ||
                    !ChdSiblingPolicy.isDirectChild(
                            treeUri.getAuthority(), treeId, selectedId)) {
                return new String[0];
            }

            Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, treeId);
            List<String> siblings = new ArrayList<>();
            boolean selectedFoundAsChd = false;
            int inspected = 0;

            try (Cursor cursor = resolver.query(childrenUri, PROJECTION, null, null, null)) {
                if (cursor == null) return new String[0];

                int idColumn = cursor.getColumnIndex(Document.COLUMN_DOCUMENT_ID);
                int nameColumn = cursor.getColumnIndex(Document.COLUMN_DISPLAY_NAME);
                int mimeColumn = cursor.getColumnIndex(Document.COLUMN_MIME_TYPE);
                if (idColumn < 0 || nameColumn < 0 || mimeColumn < 0) {
                    return new String[0];
                }

                while (cursor.moveToNext()) {
                    if (++inspected > MAX_DIRECTORY_ENTRIES) {
                        Log.w(TAG, "Pasta de CHDs muito grande; busca interrompida por segurança.");
                        return new String[0];
                    }

                    String documentId = cursor.getString(idColumn);
                    String displayName = cursor.getString(nameColumn);
                    String mimeType = cursor.getString(mimeColumn);
                    if (documentId == null || Document.MIME_TYPE_DIR.equals(mimeType) ||
                            !ChdSiblingPolicy.isChdFileName(displayName)) {
                        continue;
                    }

                    if (selectedId.equals(documentId)) {
                        selectedFoundAsChd = true;
                    } else {
                        siblings.add(
                                DocumentsContract.buildDocumentUriUsingTree(treeUri, documentId)
                                        .toString()
                        );
                    }
                }
            }

            // Never return unrelated files from a folder when the chosen image is not
            // one of its direct CHD children.
            return selectedFoundAsChd ? siblings.toArray(new String[0]) : new String[0];
        } catch (Exception error) {
            Log.w(TAG, "Não foi possível listar os CHDs da pasta concedida.", error);
            return new String[0];
        }
    }
}
