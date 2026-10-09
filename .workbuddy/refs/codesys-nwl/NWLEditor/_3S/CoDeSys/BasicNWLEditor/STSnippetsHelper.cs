using System.Collections.Generic;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.NWLEditor;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.BasicNWLEditor;

public class STSnippetsHelper
{
	private GfxEdControl _gfxEdControl;

	private LDictionary<long, STSnippetControl> _stControls = new LDictionary<long, STSnippetControl>();

	public STSnippetsHelper(GfxEdControl gfxEdControl)
	{
		_gfxEdControl = gfxEdControl;
	}

	public void Select(long nPosition, int nLength)
	{
		foreach (KeyValuePair<long, STSnippetControl> stControl in _stControls)
		{
			if (stControl.Value.Editor != null && stControl.Value.ContainsFocus)
			{
				((IEditorView)stControl.Value.Editor).Select(nPosition, nLength);
			}
		}
	}

	public void RegisterSTSnippetControl(object cell)
	{
		if (cell is NWLSTSnippetCell { STSnippetControl: not null } nWLSTSnippetCell && nWLSTSnippetCell.Tag is long)
		{
			_stControls[(long)nWLSTSnippetCell.Tag] = nWLSTSnippetCell.STSnippetControl;
		}
	}

	public void UnregisterSTSnippetControl(object cell)
	{
		if (cell is NWLSTSnippetCell nWLSTSnippetCell && nWLSTSnippetCell.Tag is long)
		{
			_stControls.Remove((long)nWLSTSnippetCell.Tag);
		}
	}

	public bool GetSelection(out long nPosition, out int nLength)
	{
		nPosition = -1L;
		nLength = 0;
		foreach (KeyValuePair<long, STSnippetControl> stControl in _stControls)
		{
			if (stControl.Value.Editor != null)
			{
				((IEditorView)stControl.Value.Editor).GetSelection(ref nPosition, ref nLength);
				if (stControl.Value.ContainsFocus && nPosition > 0)
				{
					return true;
				}
			}
		}
		return false;
	}

	public void ApplyOnlineMode(OnlineState onlineState, bool bVisible)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ac: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		if (onlineState.InstancePath != null && bVisible)
		{
			DisposeSTSnippetControls();
			IList<NWLSTSnippetCell> list = Common.CollectCells<NWLSTSnippetCell>(_gfxEdControl.Cells);
			if (list != null && list.Any())
			{
				foreach (NWLSTSnippetCell item in list)
				{
					STSnippetControl sTSnippetControl = item.InitWithOnlineState(onlineState);
					if (sTSnippetControl != null && !string.IsNullOrEmpty(sTSnippetControl.STContent))
					{
						if (item.Tag is long)
						{
							_stControls.Add((long)item.Tag, sTSnippetControl);
						}
						_gfxEdControl.Controls.Add(sTSnippetControl);
					}
				}
			}
		}
		else if ((!bVisible || onlineState.InstancePath == null) && _stControls.Any())
		{
			DisposeSTSnippetControls();
		}
		DisableTabStop(_gfxEdControl);
	}

	private void DisposeSTSnippetControls()
	{
		foreach (KeyValuePair<long, STSnippetControl> stControl in _stControls)
		{
			STSnippetControl value = stControl.Value;
			_gfxEdControl.Controls.Remove(value);
			value.Dispose();
			value = null;
		}
		_stControls.Clear();
	}

	private void DisableTabStop(Control control)
	{
		if (!(control is GfxEdControl))
		{
			control.TabStop = false;
		}
		foreach (Control control2 in control.Controls)
		{
			DisableTabStop(control2);
		}
	}

	public void ReplaceInSTSnippets(long nId, long nPosition, int nLength, string stReplacement)
	{
		if (_stControls.TryGetValue(nId, out var value) && value.Editor is IEditorBasedFindReplace)
		{
			IIECTextEditor editor = value.Editor;
			((IEditorBasedFindReplace)((editor is IEditorBasedFindReplace) ? editor : null)).UndoableReplace(nPosition, nLength, stReplacement);
		}
	}
}
