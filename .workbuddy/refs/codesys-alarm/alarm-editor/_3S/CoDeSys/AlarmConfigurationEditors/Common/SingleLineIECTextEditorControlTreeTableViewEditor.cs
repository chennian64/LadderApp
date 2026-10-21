using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal class SingleLineIECTextEditorControlTreeTableViewEditor : ProblemIndicatingTreeTableViewRenderer, ITreeTableViewEditor2, ITreeTableViewEditor
{
	private static readonly Color BUTTON_BACK_COLOR = Color.FromArgb(212, 208, 200);

	private const int PREVIEW_BUTTON_WIDTH = 23;

	private const int PREVIEW_BUTTON_HEIGHT = 18;

	private int _iMinWidth;

	private IsRowActive _isRowActive;

	private int _iProjectHandle;

	private Guid _applObjectGuid;

	private IInputAssistantCategory[] _inputAssistantCategories;

	private IInputAssistantCategory[] _intelliSenseCategories;

	private IInputAssistantCategoriesProvider _inputAssistantCategoriesProvider;

	private int _iDistinguishingColumn;

	private IAlarmObjectEditorModelListener _alarmObjectEditorModelListener;

	private AbstractTreeTableModel _treeTableModel;

	internal SingleLineIECTextEditorControlTreeTableViewEditor(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, int iMinWidth, IsRowActive isRowActive, IAlarmObjectEditorModelListener alarmObjectEditorModelListener, AbstractTreeTableModel treeTableModel)
		: base(iMinWidth, bDisabled: false)
	{
		_iProjectHandle = iProjectHandle;
		_applObjectGuid = applObjectGuid;
		_inputAssistantCategories = inputAssistantCategories;
		_intelliSenseCategories = intelliSenseCategories;
		_iMinWidth = iMinWidth;
		_isRowActive = isRowActive;
		_alarmObjectEditorModelListener = alarmObjectEditorModelListener;
		_treeTableModel = treeTableModel;
	}

	internal SingleLineIECTextEditorControlTreeTableViewEditor(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, int iMinWidth, IsRowActive isRowActive, IInputAssistantCategoriesProvider inputAssistantCategoriesProvider, int iDistinguishingColumn, IAlarmObjectEditorModelListener alarmObjectEditorModelListener, AbstractTreeTableModel treeTableModel)
		: base(iMinWidth, bDisabled: false)
	{
		_iProjectHandle = iProjectHandle;
		_applObjectGuid = applObjectGuid;
		_inputAssistantCategories = inputAssistantCategories;
		_intelliSenseCategories = intelliSenseCategories;
		_iMinWidth = iMinWidth;
		_isRowActive = isRowActive;
		_inputAssistantCategoriesProvider = inputAssistantCategoriesProvider;
		_iDistinguishingColumn = iDistinguishingColumn;
		_alarmObjectEditorModelListener = alarmObjectEditorModelListener;
		_treeTableModel = treeTableModel;
	}

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		if (_inputAssistantCategoriesProvider != null)
		{
			object distingguishingObject = node.CellValues[_iDistinguishingColumn];
			IInputAssistantCategory[] categories = _inputAssistantCategoriesProvider.GetCategories(distingguishingObject);
			if (categories != null)
			{
				_inputAssistantCategories = categories;
			}
		}
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable);
		object obj = node.CellValues[nColumnIndex];
		bounds.Y -= 4;
		bounds.Height += 4;
		SingleLineIECTextEditorControl singleLineIECTextEditorControl = new SingleLineIECTextEditorControl();
		singleLineIECTextEditorControl.InitializeIntellisense(_iProjectHandle, _applObjectGuid, _inputAssistantCategories, _intelliSenseCategories, _alarmObjectEditorModelListener, _treeTableModel);
		singleLineIECTextEditorControl.Bounds = bounds;
		singleLineIECTextEditorControl.BackColor = view.BackColor;
		singleLineIECTextEditorControl.LaunchInputAssistantButton.BackColor = BUTTON_BACK_COLOR;
		string text = string.Empty;
		if (obj != null)
		{
			if (!(obj is IDetailAdapter detailAdapter))
			{
				text = obj.ToString();
			}
			else if (!detailAdapter.Incomplete)
			{
				text = detailAdapter.Details;
			}
		}
		bool flag = true;
		if (string.IsNullOrEmpty(text))
		{
			if (cImmediate != 0)
			{
				text = new string(new char[1] { cImmediate });
			}
			flag = false;
		}
		singleLineIECTextEditorControl.Text = text;
		Rectangle iECTextEditorBounds = new Rectangle(2, 2, bounds.Width - 30, bounds.Height - 2);
		singleLineIECTextEditorControl.SetIECTextEditorBounds(iECTextEditorBounds);
		if (flag)
		{
			singleLineIECTextEditorControl.SelectAll();
		}
		else
		{
			singleLineIECTextEditorControl.SetCursorToEnd();
		}
		return singleLineIECTextEditorControl;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		object result = null;
		if (control is SingleLineIECTextEditorControl)
		{
			result = ((SingleLineIECTextEditorControl)control).Text;
		}
		return result;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}

	public void SetPositionOffset(long lPositionOffset, Control control)
	{
		int nOffset = 0;
		int nLength = 0;
		ControlPositionHelper.SplitPosition(lPositionOffset, out nOffset, out nLength);
		((SingleLineIECTextEditorControl)control).Select(nOffset, nLength);
	}

	public long GetPositionOffset(Control control)
	{
		SingleLineIECTextEditorControl obj = (SingleLineIECTextEditorControl)control;
		int selectionStart = obj.SelectionStart;
		int selectionLength = obj.SelectionLength;
		return ControlPositionHelper.CombinePosition(selectionStart, selectionLength);
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node != null)
		{
			if (IsStoredColumnWidthAvailable(node, nColumnIndex))
			{
				return base.GetPreferredWidth(node, nColumnIndex, g);
			}
			string text = node.CellValues[nColumnIndex] as string;
			if (string.IsNullOrEmpty(text) && _iMinWidth >= 0)
			{
				return _iMinWidth;
			}
			TreeTableView view = node.View;
			if (view != null)
			{
				base.GetStringFormat(view, nColumnIndex);
				using Font font = new Font(view.Font, base.GetFontStyle(node, nColumnIndex));
				int val = TextRenderer.MeasureText(text, font).Width + 2;
				return Math.Min(_iMinWidth, val);
			}
		}
		return _iMinWidth;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		base.DrawCell(node, nColumnIndex, g);
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		if (_isRowActive != null && _isRowActive(node))
		{
			Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable);
			SolidBrush brush = new SolidBrush(Color.LightGray);
			Pen pen = new Pen(brush);
			Rectangle rect = default(Rectangle);
			rect.X = bounds.X + bounds.Width - 21;
			rect.Y = bounds.Y + 2;
			rect.Width = 14;
			rect.Height = 11;
			g.DrawRectangle(pen, rect);
			Rectangle rectangle = default(Rectangle);
			rectangle.X = bounds.X + bounds.Width - 20;
			rectangle.Y = bounds.Y;
			rectangle.Width = 22;
			rectangle.Height = 14;
			g.DrawString("...", view.Font, brush, rectangle);
		}
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
