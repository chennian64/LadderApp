using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TreeTableViewColumn
{
	private HorizontalAlignment _alignment;

	private bool _bEditable = true;

	private ITreeTableViewEditor _editor = TextBoxTreeTableViewEditor.TextBox;

	private object _oTag;

	private ITreeTableViewRenderer _renderer = LabelTreeTableViewRenderer.NormalString;

	private string _stName = string.Empty;

	public HorizontalAlignment Alignment => _alignment;

	public bool Editable => _bEditable;

	public ITreeTableViewEditor Editor => _editor;

	public string Name => _stName;

	public ITreeTableViewRenderer Renderer => _renderer;

	public object Tag
	{
		get
		{
			return _oTag;
		}
		set
		{
			_oTag = value;
		}
	}

	public TreeTableViewColumn(string stName, HorizontalAlignment alignment, ITreeTableViewRenderer renderer, ITreeTableViewEditor editor, bool bEditable)
	{
		if (stName == null)
		{
			throw new ArgumentNullException("stName");
		}
		if (renderer == null)
		{
			throw new ArgumentNullException("renderer");
		}
		if (editor == null)
		{
			throw new ArgumentNullException("editor");
		}
		_stName = stName;
		_alignment = alignment;
		_renderer = renderer;
		_editor = editor;
		_bEditable = bEditable;
	}
}
