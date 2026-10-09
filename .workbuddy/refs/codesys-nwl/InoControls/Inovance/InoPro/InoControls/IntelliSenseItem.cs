using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class IntelliSenseItem : IComparable
{
	private Icon _icon;

	private string _mainText;

	private string _decorationText;

	private string _insertionText;

	private string _description;

	private string[] _filterScope;

	private object _tag;

	public Icon Icon => _icon;

	public string MainText => _mainText;

	public string DecorationText => _decorationText;

	public string InsertionText => _insertionText;

	public string Description => _description;

	public string[] FilterScopes => _filterScope;

	public object Tag => _tag;

	public void AppendInsertionText(string appendedTail)
	{
		if (_insertionText != null)
		{
			_insertionText += appendedTail;
		}
	}

	public IntelliSenseItem(Icon icon, string mainText, string decorationText, string insertionText, string description, string[] filterScope, object tag)
	{
		_icon = icon;
		_mainText = mainText;
		_decorationText = decorationText;
		_insertionText = insertionText;
		_description = description;
		_filterScope = filterScope;
		_tag = tag;
	}

	public IntelliSenseItem(Icon icon, string mainText, string decorationText, string insertionText, string description, string[] filterScope)
		: this(icon, mainText, decorationText, insertionText, description, filterScope, null)
	{
	}

	public IntelliSenseItem(Icon icon, string mainText, string description)
		: this(icon, mainText, null, mainText, description, null)
	{
	}

	public IntelliSenseItem(Icon icon, string mainText, string decorationText, string insertionText, string description)
		: this(icon, mainText, decorationText, insertionText, description, null)
	{
	}

	public virtual int CompareTo(object obj)
	{
		if (_mainText == null)
		{
			_ = string.Empty;
		}
		string strB = ((IntelliSenseItem)obj).MainText ?? string.Empty;
		return _mainText.CompareTo(strB);
	}
}
