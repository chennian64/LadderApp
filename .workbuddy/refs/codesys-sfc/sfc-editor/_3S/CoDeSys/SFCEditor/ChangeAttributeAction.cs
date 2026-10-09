using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class ChangeAttributeAction : AbstractAction
{
	private long _idAttribute;

	protected string _stText;

	protected string _stOldText;

	private bool _bSuppressFirstOnly;

	public override string Description => string.Empty;

	public ChangeAttributeAction(SFCEditor editor, long idAttribute, string stText, bool bSelection)
		: this(editor, idAttribute, stText, bSelection, bSuppressFirstSelectionOnly: false)
	{
	}

	public ChangeAttributeAction(SFCEditor editor, long idAttribute, string stText, bool bSelection, bool bSuppressFirstSelectionOnly)
		: base(editor, bSelection)
	{
		_bSuppressFirstOnly = bSuppressFirstSelectionOnly;
		_idAttribute = idAttribute;
		_stText = stText;
		ISFCAttribute attribute = GetAttribute(idAttribute, bWriteAccess: false);
		if (attribute != null)
		{
			_stOldText = attribute.Value.Value;
		}
		_id = _idAttribute;
	}

	protected void SetValue(ISFCAttribute attribute, string stText)
	{
		if (attribute != null)
		{
			attribute.Value.Value = stText;
		}
	}

	public override LList<long> Undo(bool bUpdate)
	{
		ISFCAttribute attribute = GetAttribute(_idAttribute, bWriteAccess: true);
		if (attribute != null)
		{
			SetValue(attribute, _stOldText);
			if (bUpdate)
			{
				_editor.RefreshEditorContent(bReset: false);
			}
		}
		LList<long> lList = new LList<long>();
		if (_bSelection)
		{
			lList.Add(_idAttribute);
		}
		return lList;
	}

	public override LList<long> Redo(bool bUpdate)
	{
		ISFCAttribute attribute = GetAttribute(_idAttribute, bWriteAccess: true);
		if (attribute != null)
		{
			SetValue(attribute, _stText);
			if (bUpdate)
			{
				_editor.RefreshEditorContent(bReset: false);
			}
		}
		LList<long> lList = new LList<long>();
		if (_bSelection)
		{
			lList.Add(_idAttribute);
		}
		if (_bSuppressFirstOnly)
		{
			_bSelection = true;
		}
		return lList;
	}
}
