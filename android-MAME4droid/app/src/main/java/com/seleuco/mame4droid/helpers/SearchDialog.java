package com.seleuco.mame4droid.helpers;

import android.app.AlertDialog;
import android.content.DialogInterface;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.TextView;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;

/**
 * Text to search for in the list of games. MAME draws its own list, which can't
 * take an input method; this field can, so it works for Chinese too. The list
 * behind it follows while typing.
 */
public class SearchDialog {

	/** Typing goes on for this long before the list follows. */
	private static final int DELAY = 200;

	private static AlertDialog current = null;

	/** Call on the UI thread. */
	public static void show(MAME4droid mm) {
		if (current != null || mm.isFinishing())
			return;

		final EditText edit = new EditText(mm);
		edit.setInputType(InputType.TYPE_CLASS_TEXT);
		edit.setImeOptions(EditorInfo.IME_ACTION_SEARCH
				| EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
		edit.setHint(R.string.search_hint);
		// what the list was searched for, ready to be typed over
		String text = Emulator.getValueStr(Emulator.SEARCH_TEXT);
		if (text != null && text.length() != 0) {
			edit.setText(text);
			edit.selectAll();
		}

		final Handler handler = new Handler(Looper.getMainLooper());
		final Runnable send = new Runnable() {
			@Override
			public void run() {
				Emulator.setValueStr(Emulator.SEARCH_TEXT, edit.getText().toString().trim());
			}
		};
		edit.addTextChangedListener(new TextWatcher() {
			@Override
			public void beforeTextChanged(CharSequence s, int start, int count, int after) {
			}

			@Override
			public void onTextChanged(CharSequence s, int start, int before, int count) {
			}

			@Override
			public void afterTextChanged(Editable s) {
				handler.removeCallbacks(send);
				handler.postDelayed(send, DELAY);
			}
		});

		int margin = (int) (20 * mm.getResources().getDisplayMetrics().density);
		FrameLayout frame = new FrameLayout(mm);
		FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
				FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.WRAP_CONTENT);
		params.setMargins(margin, margin / 2, margin, 0);
		frame.addView(edit, params);

		final AlertDialog dialog = new AlertDialog.Builder(mm)
				.setView(frame)
				.setPositiveButton(R.string.search_done, null)
				.setNeutralButton(R.string.search_clear, null)
				.create();
		dialog.setOnDismissListener(new DialogInterface.OnDismissListener() {
			@Override
			public void onDismiss(DialogInterface d) {
				// don't lose what was typed just before
				if (handler.hasCallbacks(send)) {
					handler.removeCallbacks(send);
					send.run();
				}
				current = null;
			}
		});
		edit.setOnEditorActionListener(new TextView.OnEditorActionListener() {
			@Override
			public boolean onEditorAction(TextView v, int action, KeyEvent event) {
				if (event == null || event.getAction() == KeyEvent.ACTION_DOWN)
					dialog.dismiss();
				return true;
			}
		});

		// at the top and without dimming, so that the list can be seen
		Window window = dialog.getWindow();
		if (window != null) {
			window.setGravity(Gravity.TOP);
			window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
			window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE
					| WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
		}

		current = dialog;
		dialog.show();
		edit.requestFocus();
		// this one only empties the field
		dialog.getButton(DialogInterface.BUTTON_NEUTRAL).setOnClickListener(new View.OnClickListener() {
			@Override
			public void onClick(View v) {
				edit.setText("");
			}
		});
	}
}
