/*
 * This file is part of MAME4droid.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
package com.seleuco.mame4droid;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * Reads the folder with the user's ROMs in the preview process. SAFHelper belongs
 * to the activity, and keeps a cache on disk that only one process may write.
 * <p>
 * The emulator asks for many files that don't exist. For folders on the device a
 * document ID is made from the path, so one look at the parent folder is enough
 * to tell, and thousands of ROMs never have to be listed. Others are listed.
 */
final class PreviewFiles {

	private static final String DEVICE_STORAGE = "com.android.externalstorage.documents";

	private static final class Entry {
		String id;
		String name;
		long size;
		long modified;
		boolean folder;
	}

	private static final class Listing {
		ArrayList<Entry> entries;
		int position;
	}

	private final ContentResolver resolver;
	private final String prefix;
	private final Uri root;
	private final String rootId;
	private final boolean direct;

	private final Map<String, ArrayList<Entry>> listed = new HashMap<>();
	private final Map<String, Boolean> folders = new HashMap<>();
	private final Set<String> missing = new HashSet<>();
	private final Map<Integer, Listing> open = new HashMap<>();
	private int next = 0;

	PreviewFiles(Context context, String prefix, Uri root) {
		this.resolver = context.getContentResolver();
		this.prefix = prefix;
		this.root = root;
		this.rootId = DocumentsContract.getTreeDocumentId(root);
		this.direct = DEVICE_STORAGE.equals(root.getAuthority());
	}

	synchronized int openFile(String path, String mode) {
		String name = relative(path);
		if (name == null || name.length() == 0 || mode.contains("w") || missing.contains(name))
			return -1;
		try {
			String id;
			if (direct) {
				int separator = name.lastIndexOf('/');
				if (separator > 0 && !isFolder(name.substring(0, separator)))
					return -1;
				id = directId(name);
			} else {
				id = find(name);
			}
			if (id != null) {
				ParcelFileDescriptor file = resolver.openFileDescriptor(DocumentsContract.buildDocumentUriUsingTree(root, id), "r");
				if (file != null)
					return file.detachFd();
			}
		} catch (Exception e) {
			// it isn't there
		}
		missing.add(name);
		return -1;
	}

	synchronized int readDir(String path) {
		String name = relative(path);
		if (name == null)
			return 0;
		ArrayList<Entry> entries = list(name);
		if (entries == null)
			return 0;
		Listing listing = new Listing();
		listing.entries = entries;
		open.put(++next, listing);
		return next;
	}

	synchronized String[] getNextDirEntry(int id) {
		Listing listing = open.get(id);
		if (listing == null || listing.position >= listing.entries.size())
			return null;
		Entry entry = listing.entries.get(listing.position++);
		return new String[]{entry.name, String.valueOf(entry.size), String.valueOf(entry.modified), entry.folder ? "D" : "F"};
	}

	synchronized void closeDir(int id) {
		open.remove(id);
	}

	/** Without what stands for the folder, and without separators around it. */
	private String relative(String path) {
		if (!path.startsWith(prefix))
			return null;
		String result = path.substring(prefix.length()).replaceAll("/+", "/");
		if (result.startsWith("/"))
			result = result.substring(1);
		if (result.endsWith("/"))
			result = result.substring(0, result.length() - 1);
		return result;
	}

	private String directId(String name) {
		if (name.length() == 0)
			return rootId;
		return rootId + (rootId.endsWith(":") || rootId.endsWith("/") ? "" : "/") + name;
	}

	private boolean isFolder(String name) {
		Boolean known = folders.get(name);
		if (known == null) {
			known = false;
			int separator = name.lastIndexOf('/');
			if (separator < 0 || isFolder(name.substring(0, separator))) {
				try (Cursor c = resolver.query(DocumentsContract.buildDocumentUriUsingTree(root, directId(name)),
						new String[]{Document.COLUMN_MIME_TYPE}, null, null, null)) {
					known = c != null && c.moveToFirst() && Document.MIME_TYPE_DIR.equals(c.getString(0));
				} catch (Exception e) {
					// it isn't there
				}
			}
			folders.put(name, known);
		}
		return known;
	}

	/** The document ID, by listing the folders on the way. */
	private String find(String name) {
		int separator = name.lastIndexOf('/');
		ArrayList<Entry> entries = list(separator < 0 ? "" : name.substring(0, separator));
		if (entries != null) {
			String wanted = name.substring(separator + 1);
			for (Entry entry : entries) {
				if (wanted.equals(entry.name))
					return entry.id;
			}
		}
		return null;
	}

	private ArrayList<Entry> list(String name) {
		if (listed.containsKey(name))
			return listed.get(name);
		ArrayList<Entry> result = null;
		String id = direct ? directId(name) : name.length() == 0 ? rootId : find(name);
		if (id != null && (!direct || name.length() == 0 || isFolder(name))) {
			try (Cursor c = resolver.query(DocumentsContract.buildChildDocumentsUriUsingTree(root, id),
					new String[]{Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
							Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED}, null, null, null)) {
				if (c != null) {
					result = new ArrayList<>();
					while (c.moveToNext()) {
						Entry entry = new Entry();
						entry.id = c.getString(0);
						entry.name = c.getString(1);
						entry.folder = Document.MIME_TYPE_DIR.equals(c.getString(2));
						entry.size = c.getLong(3);
						entry.modified = c.getLong(4);
						if (entry.name != null)
							result.add(entry);
					}
				}
			} catch (Exception e) {
				result = null;
			}
		}
		listed.put(name, result);
		return result;
	}
}
