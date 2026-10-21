#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

public class AlarmObjectEditorView : UserControl, IAlarmObjectEditorModelListener
{
	private IAlarmObjectEditorViewListener _alarmObjectEditorViewListener;

	internal static readonly Color DISABLED_TABLE_BACKGROUND_COLOR = Color.FromArgb(212, 208, 200);

	private long _nPosition;

	private int _nLength;

	private SingleLineIECTextEditorControl _lastFocussedIECTextEditorControl;

	private TreeTableView _lastFocussedTreeTableView;

	private bool _bRightMouseButtonDown;

	internal IAlarmObjectEditorViewListener AlarmObjectEditorViewListener
	{
		set
		{
			_alarmObjectEditorViewListener = value;
		}
	}

	public Control[] Panes => null;

	public Control Control => this;

	public DockingPosition DefaultDockingPosition => (DockingPosition)32;

	public DockingPosition PossibleDockingPositions => (DockingPosition)32;

	public AlarmObjectEditorView()
	{
		base.Disposed += AlarmObjectEditorView_Disposed;
	}

	private void AlarmObjectEditorView_Disposed(object sender, EventArgs e)
	{
		base.Disposed -= AlarmObjectEditorView_Disposed;
		Debug.Assert(_alarmObjectEditorViewListener != null, "Subclasses must set the IAlarmObjectEditorViewListener instance.");
		_alarmObjectEditorViewListener.PresentationLayerDisposed();
	}

	public void GetSelection(out long nPosition, out int nLength)
	{
		nPosition = _nPosition;
		nLength = _nLength;
	}

	public void Select(long nPosition, int nLength)
	{
		_nPosition = nPosition;
		_nLength = nLength;
		long nPositionId = 0L;
		short nPositionOffset = 0;
		PositionHelper.SplitPosition(nPosition, out nPositionId, out nPositionOffset);
		Select(nPosition, nLength, nPositionId, nPositionOffset);
	}

	protected virtual void Select(long nPosition, int nLength, long lPositionId, short sPositionOffset)
	{
		throw new NotImplementedException("Subclass does not implement method Select(long, int, long, short)");
	}

	public void Mark(long nPosition, int nLength, object tag)
	{
	}

	public void UnmarkAll(object tag)
	{
	}

	public int ComparePositions(long nPosition1, long nPosition2)
	{
		return 0;
	}

	protected void FocusCell(TreeTableView treeTableView, int iRow, int iCol, short sPositionOffset, int iLength, bool bStartEditing)
	{
		if (treeTableView == null || 0 > iRow || iRow >= treeTableView.Model.Sentinel.ChildCount)
		{
			return;
		}
		ITreeTableNode child = treeTableView.Model.Sentinel.GetChild(iRow);
		if (child == null)
		{
			return;
		}
		TreeTableViewNode viewNode = treeTableView.GetViewNode(child);
		if (viewNode == null)
		{
			return;
		}
		if (_lastFocussedTreeTableView != null)
		{
			_lastFocussedTreeTableView.SetEditPositionOffset(null, -1, -1L, bCancelEdit: true);
		}
		viewNode.Selected = true;
		viewNode.Focus(iCol);
		if (bStartEditing)
		{
			long lPositionOffset = ControlPositionHelper.CombinePosition(sPositionOffset, iLength);
			treeTableView.SetEditPositionOffset(viewNode, iCol, lPositionOffset, bCancelEdit: false);
		}
		_lastFocussedTreeTableView = treeTableView;
		for (int i = 0; i < treeTableView.Model.Sentinel.ChildCount; i++)
		{
			if (i == iRow)
			{
				continue;
			}
			child = treeTableView.Model.Sentinel.GetChild(i);
			if (child != null)
			{
				viewNode = treeTableView.GetViewNode(child);
				if (viewNode != null)
				{
					viewNode.Selected = false;
				}
			}
		}
	}

	protected void SetFocus(SingleLineIECTextEditorControl iecTextEditorControl, short sPositionOffset, int iLength)
	{
		if (_lastFocussedIECTextEditorControl != null && !_lastFocussedIECTextEditorControl.Equals(iecTextEditorControl))
		{
			_lastFocussedIECTextEditorControl.Select(0, 0);
		}
		iecTextEditorControl.Focus(sPositionOffset, iLength);
		_lastFocussedIECTextEditorControl = iecTextEditorControl;
	}

	protected void DeselectLastFocussedIECTextEditorControl()
	{
		if (_lastFocussedIECTextEditorControl != null)
		{
			_lastFocussedIECTextEditorControl.Select(0, 0);
		}
	}

	public void SetEnabled(bool bEnabled)
	{
		base.Enabled = bEnabled;
	}

	public virtual void FocusLost(Control control, AbstractTreeTableModel treeTableModel)
	{
	}

	public virtual void FocusGot(Control control, AbstractTreeTableModel treeTableModel, int iCaretPosition)
	{
	}

	public void SetSelection(long nPosition, int nLength)
	{
		_nPosition = nPosition;
		_nLength = nLength;
	}

	protected void ActivateTreeTableViewContextMenu(TreeTableView treeTableView)
	{
		treeTableView.MouseDown += OnTreeTableViewMouseDown;
		treeTableView.MouseUp += OnTreeTableViewMouseUp;
	}

	private void OnTreeTableViewMouseDown(object sender, MouseEventArgs e)
	{
		_bRightMouseButtonDown = MouseButtons.Right == e.Button;
	}

	private void OnTreeTableViewMouseUp(object sender, MouseEventArgs e)
	{
		if (MouseButtons.Right == e.Button)
		{
			APEnvironment.Engine.Frame.DisplayContextMenu(Guids.EDITOBJECT, (Guid[])null, (ContextMenuFilterCallback)null, (Control)this, PointToClient(Control.MousePosition));
		}
		_bRightMouseButtonDown = false;
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		base.Name = "AlarmObjectEditorView";
		base.ResumeLayout(false);
	}
}
