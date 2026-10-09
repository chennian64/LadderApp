using System;
using System.Collections;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Resources;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class TreeViewEx : TreeView
{
	private enum Images
	{
		Plus,
		Minus,
		Checked,
		Unchecked
	}

	private TreeNode _anchorNode;

	private TreeNode _caretNode;

	private TreeNode _clickNode;

	private bool _doLabelEditOnMouseUp;

	private WeakMulticastDelegate _ehAfterSelectEx;

	private WeakMulticastDelegate _ehBeforeSelectEx;

	private WeakMulticastDelegate _ehSelectionChanged;

	private WeakMulticastDelegate _ehTriggerContextMenu;

	private ImageList _internalImageList;

	private Pen _linePen;

	private int _nCheckBoxWidth;

	private int _nImageWidth;

	private int _nPlusMinusWidth;

	private Hashtable _selectedNodes = new Hashtable();

	private StringFormat _stringFormat = new StringFormat(StringFormat.GenericTypographic);

	private IContainer components;

	public TreeNode AnchorNode
	{
		get
		{
			return _anchorNode;
		}
		set
		{
			_anchorNode = value;
			Refresh();
		}
	}

	public TreeNode CaretNode
	{
		get
		{
			return _caretNode;
		}
		set
		{
			_caretNode = value;
			Refresh();
		}
	}

	public new virtual TreeNode SelectedNode
	{
		get
		{
			throw new InvalidOperationException();
		}
		set
		{
			SelectedNodes = new TreeNode[1] { value };
		}
	}

	public TreeNode[] SelectedNodes
	{
		get
		{
			ICollection keys = _selectedNodes.Keys;
			TreeNode[] array = new TreeNode[keys.Count];
			keys.CopyTo(array, 0);
			return array;
		}
		set
		{
			DeselectAllNodes(bFireSelectionChanged: false);
			SelectNodes(value, bFireSelectionChanged: true);
			Refresh();
		}
	}

	public event TreeViewExEventHandler AfterSelectEx
	{
		add
		{
			_ehAfterSelectEx = WeakMulticastDelegate.CombineUnique(_ehAfterSelectEx, value);
		}
		remove
		{
			_ehAfterSelectEx = WeakMulticastDelegate.Remove(_ehAfterSelectEx, value);
		}
	}

	public event TreeViewExCancelEventHandler BeforeSelectEx
	{
		add
		{
			_ehBeforeSelectEx = WeakMulticastDelegate.CombineUnique(_ehBeforeSelectEx, value);
		}
		remove
		{
			_ehBeforeSelectEx = WeakMulticastDelegate.Remove(_ehBeforeSelectEx, value);
		}
	}

	public event EventHandler SelectionChanged
	{
		add
		{
			_ehSelectionChanged = WeakMulticastDelegate.CombineUnique(_ehSelectionChanged, value);
		}
		remove
		{
			_ehSelectionChanged = WeakMulticastDelegate.Remove(_ehSelectionChanged, value);
		}
	}

	public event TreeViewExContextMenuEventHandler TriggerContextMenu
	{
		add
		{
			_ehTriggerContextMenu = WeakMulticastDelegate.CombineUnique(_ehTriggerContextMenu, value);
		}
		remove
		{
			_ehTriggerContextMenu = WeakMulticastDelegate.Remove(_ehTriggerContextMenu, value);
		}
	}

	public TreeViewEx()
	{
		_stringFormat.Alignment = StringAlignment.Near;
		_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		_stringFormat.LineAlignment = StringAlignment.Center;
		_stringFormat.Trimming = StringTrimming.None;
		_linePen = new Pen(SystemColors.Control);
		_linePen.DashStyle = DashStyle.Dot;
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
	}

	private static int CompareNodes(TreeNode firstNode, TreeNode secondNode)
	{
		ArrayList arrayList = new ArrayList();
		ArrayList arrayList2 = new ArrayList();
		while (firstNode != null)
		{
			arrayList.Insert(0, firstNode);
			firstNode = firstNode.Parent;
		}
		while (secondNode != null)
		{
			arrayList2.Insert(0, secondNode);
			secondNode = secondNode.Parent;
		}
		for (int i = 0; i < Math.Min(arrayList.Count, arrayList2.Count); i++)
		{
			if (arrayList[i] != arrayList2[i])
			{
				return ((TreeNode)arrayList[i]).Index - ((TreeNode)arrayList2[i]).Index;
			}
		}
		return arrayList.Count - arrayList2.Count;
	}

	private void DeselectAllNodes(bool bFireSelectionChanged)
	{
		TreeNode[] selectedNodes = SelectedNodes;
		foreach (TreeNode node in selectedNodes)
		{
			DeselectNode(node, bFireSelectionChanged: false);
		}
		if (bFireSelectionChanged && _ehSelectionChanged != null)
		{
			object[] args = new object[2]
			{
				this,
				EventArgs.Empty
			};
			_ehSelectionChanged.Invoke(args);
		}
	}

	private void DeselectNode(TreeNode node, bool bFireSelectionChanged)
	{
		TreeViewExCancelEventArgs treeViewExCancelEventArgs = new TreeViewExCancelEventArgs(node, bSelect: false);
		if (_ehBeforeSelectEx != null)
		{
			object[] args = new object[2] { this, treeViewExCancelEventArgs };
			_ehBeforeSelectEx.Invoke(args);
		}
		if (!treeViewExCancelEventArgs.Cancel)
		{
			if (_selectedNodes.ContainsKey(node))
			{
				_selectedNodes.Remove(node);
			}
			new TreeViewExEventArgs(node, bSelect: false);
			if (_ehAfterSelectEx != null)
			{
				object[] args2 = new object[2] { this, treeViewExCancelEventArgs };
				_ehAfterSelectEx.Invoke(args2);
			}
			if (bFireSelectionChanged && _ehSelectionChanged != null)
			{
				object[] args3 = new object[2]
				{
					this,
					EventArgs.Empty
				};
				_ehSelectionChanged.Invoke(args3);
			}
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void DrawBackground(Graphics g, TreeNode node)
	{
		bool flag = IsNodeSelected(node) || node == _clickNode;
		if (!base.ContainsFocus && base.HideSelection)
		{
			flag = false;
		}
		Rectangle realNodeBounds = GetRealNodeBounds(g, node);
		if (base.FullRowSelect)
		{
			realNodeBounds.X = 0;
			realNodeBounds.Width = base.Width;
		}
		realNodeBounds.Width--;
		realNodeBounds.Height--;
		if (base.ContainsFocus)
		{
			_ = SystemPens.Highlight;
		}
		else
		{
			new Pen(SystemColors.InactiveCaption);
		}
		if (flag)
		{
			Brush brush = ((!base.ContainsFocus) ? new SolidBrush(SystemColors.InactiveCaption) : new SolidBrush(SystemColors.Highlight));
			g.FillRectangle(brush, realNodeBounds);
		}
		if (node == _caretNode && base.ContainsFocus)
		{
			ControlPaint.DrawFocusRectangle(g, realNodeBounds, ForeColor, BackColor);
		}
	}

	private void DrawCheckBox(Graphics g, TreeNode node)
	{
		if (base.CheckBoxes)
		{
			int index = (node.Checked ? 2 : 3);
			Rectangle realNodeBounds = GetRealNodeBounds(g, node);
			_internalImageList.Draw(g, realNodeBounds.Left - _nImageWidth - _nCheckBoxWidth, (realNodeBounds.Top + realNodeBounds.Bottom - _internalImageList.ImageSize.Height) / 2, _internalImageList.ImageSize.Width, _internalImageList.ImageSize.Height, index);
		}
	}

	private void DrawImage(Graphics g, TreeNode node)
	{
		if (base.ImageList != null)
		{
			int num = ((!IsNodeSelected(node)) ? ((node.ImageIndex >= 0) ? node.ImageIndex : base.ImageIndex) : ((node.SelectedImageIndex >= 0) ? node.SelectedImageIndex : base.SelectedImageIndex));
			Rectangle realNodeBounds = GetRealNodeBounds(g, node);
			if (num >= 0 && num < base.ImageList.Images.Count)
			{
				base.ImageList.Draw(g, realNodeBounds.Left - _nImageWidth, (realNodeBounds.Top + realNodeBounds.Bottom - base.ImageList.ImageSize.Height) / 2, base.ImageList.ImageSize.Width, base.ImageList.ImageSize.Height, num);
			}
		}
	}

	private void DrawLines(Graphics g, TreeNode node)
	{
		if (!base.ShowLines)
		{
			return;
		}
		Rectangle realNodeBounds = GetRealNodeBounds(g, node);
		int num = realNodeBounds.Left - _nImageWidth - _nCheckBoxWidth - base.Indent / 2 - 1;
		int top = realNodeBounds.Top;
		int bottom = realNodeBounds.Bottom;
		int num2 = (top + bottom) / 2 - 1;
		bool flag = true;
		int num3 = num;
		while (node != null)
		{
			if (GetNextSibling(node) == null)
			{
				if (flag)
				{
					g.DrawLine(SystemPens.Control, num, top, num, num2);
				}
			}
			else
			{
				g.DrawLine(SystemPens.Control, num, top, num, bottom);
			}
			node = node.Parent;
			num -= base.Indent;
			flag = false;
		}
		g.DrawLine(SystemPens.Control, num3, num2, num3 + base.Indent / 2, num2);
	}

	private void DrawPlusMinus(Graphics g, TreeNode node)
	{
		if (base.ShowPlusMinus && node.Nodes.Count > 0)
		{
			int index = (node.IsExpanded ? 1 : 0);
			Rectangle realNodeBounds = GetRealNodeBounds(g, node);
			_internalImageList.Draw(g, realNodeBounds.Left - _nImageWidth - _nCheckBoxWidth - _nPlusMinusWidth, (realNodeBounds.Top + realNodeBounds.Bottom - _internalImageList.ImageSize.Height) / 2, _internalImageList.ImageSize.Width, _internalImageList.ImageSize.Height, index);
		}
	}

	private void DrawText(Graphics g, TreeNode node)
	{
		Font font = ((node.NodeFont != null) ? node.NodeFont : Font);
		Brush brush = null;
		Rectangle realNodeBounds = GetRealNodeBounds(g, node);
		brush = ((!base.ContainsFocus || !IsNodeSelected(node)) ? SystemBrushes.ControlText : SystemBrushes.HighlightText);
		if (base.HotTracking)
		{
			Point pt = PointToClient(Control.MousePosition);
			if (realNodeBounds.Contains(pt))
			{
				font = new Font(font, font.Style | FontStyle.Underline);
				brush = SystemBrushes.HotTrack;
			}
		}
		g.DrawString(node.Text, font, brush, realNodeBounds, _stringFormat);
	}

	private TreeNode GetNextNode(TreeNode node)
	{
		if (node.Nodes.Count != 0)
		{
			return node.Nodes[0];
		}
		TreeNode nextSibling = GetNextSibling(node);
		if (nextSibling != null)
		{
			return nextSibling;
		}
		for (TreeNode treeNode = node.Parent; treeNode != null; treeNode = treeNode.Parent)
		{
			nextSibling = GetNextSibling(treeNode);
			if (nextSibling != null)
			{
				return nextSibling;
			}
		}
		return null;
	}

	private TreeNode GetNextSibling(TreeNode node)
	{
		int index = node.Index;
		if (node.Parent == null)
		{
			if (index + 1 < base.Nodes.Count)
			{
				return base.Nodes[index + 1];
			}
		}
		else if (index + 1 < node.Parent.Nodes.Count)
		{
			return node.Parent.Nodes[index + 1];
		}
		return null;
	}

	private TreeNode[] GetNodeRange(TreeNode startNode, TreeNode endNode, bool bVisibleOnly)
	{
		ArrayList arrayList = new ArrayList();
		if (CompareNodes(startNode, endNode) > 0)
		{
			startNode = endNode;
			endNode = startNode;
		}
		for (TreeNode treeNode = startNode; treeNode != endNode; treeNode = GetNextNode(treeNode))
		{
			if (!bVisibleOnly || IsNodeVisible(treeNode))
			{
				arrayList.Add(treeNode);
			}
		}
		arrayList.Add(endNode);
		TreeNode[] array = new TreeNode[arrayList.Count];
		arrayList.CopyTo(array);
		return array;
	}

	private Rectangle GetRealNodeBounds(Graphics g, TreeNode node)
	{
		Rectangle bounds = node.Bounds;
		Font font = ((node.NodeFont != null) ? node.NodeFont : Font);
		bounds.Width = (int)Math.Ceiling(g.MeasureString(node.Text, font, -1, _stringFormat).Width);
		return bounds;
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.Resources.ResourceManager resourceManager = new System.Resources.ResourceManager(typeof(Inovance.InoPro.InoControls.TreeViewEx));
		this._internalImageList = new System.Windows.Forms.ImageList(this.components);
		this._internalImageList.ColorDepth = System.Windows.Forms.ColorDepth.Depth8Bit;
		this._internalImageList.ImageSize = new System.Drawing.Size(15, 15);
		this._internalImageList.ImageStream = (System.Windows.Forms.ImageListStreamer)resourceManager.GetObject("_internalImageList.ImageStream");
		this._internalImageList.TransparentColor = System.Drawing.Color.Magenta;
	}

	public bool IsNodeSelected(TreeNode node)
	{
		return _selectedNodes.ContainsKey(node);
	}

	private static bool IsNodeVisible(TreeNode node)
	{
		if (node == null)
		{
			return false;
		}
		for (node = node.Parent; node != null; node = node.Parent)
		{
			if (!node.IsExpanded)
			{
				return false;
			}
		}
		return true;
	}

	protected override void OnBeforeSelect(TreeViewCancelEventArgs e)
	{
		if (e.Action != 0)
		{
			_caretNode = e.Node;
			if ((Control.ModifierKeys & Keys.Control) != 0)
			{
				_anchorNode = e.Node;
				ToggleNodeSelection(e.Node);
			}
			else if ((Control.ModifierKeys & Keys.Shift) != 0)
			{
				DeselectAllNodes(bFireSelectionChanged: false);
				SelectNodes(GetNodeRange(_anchorNode, e.Node, bVisibleOnly: true), bFireSelectionChanged: true);
			}
			else
			{
				_anchorNode = e.Node;
				DeselectAllNodes(bFireSelectionChanged: false);
				SelectNode(e.Node, bFireSelectionChanged: true);
			}
		}
		e.Cancel = true;
		Refresh();
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		if (_clickNode != null && IsNodeSelected(_clickNode) && base.ContainsFocus && Control.ModifierKeys == Keys.None && base.LabelEdit)
		{
			_doLabelEditOnMouseUp = true;
		}
	}

	protected override void OnGotFocus(EventArgs e)
	{
		base.OnGotFocus(e);
		Refresh();
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		bool flag = (e.KeyData & Keys.Control) > Keys.None;
		bool flag2 = (e.KeyData & Keys.Shift) > Keys.None;
		switch (e.KeyData)
		{
		case Keys.Add:
			if (_caretNode != null)
			{
				_caretNode.Expand();
			}
			e.Handled = true;
			break;
		case Keys.Subtract:
			if (_caretNode != null)
			{
				_caretNode.Collapse();
			}
			e.Handled = true;
			break;
		case Keys.Escape:
			DeselectAllNodes(bFireSelectionChanged: true);
			Refresh();
			e.Handled = true;
			break;
		case Keys.Space:
			if (_caretNode != null)
			{
				ToggleNodeSelection(_caretNode);
				Refresh();
			}
			e.Handled = true;
			break;
		case Keys.Prior:
		case Keys.Prior | Keys.Shift:
		case Keys.Prior | Keys.Control:
		{
			TreeNode treeNode5 = _caretNode;
			TreeNode treeNode6 = null;
			int num2 = base.VisibleCount - 1;
			while (num2 >= 0 && treeNode5 != null)
			{
				treeNode6 = treeNode5;
				treeNode5 = treeNode5.PrevVisibleNode;
				num2--;
			}
			if (treeNode6 != null)
			{
				_caretNode = treeNode6;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode6;
						SelectNode(treeNode6, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.Next:
		case Keys.Next | Keys.Shift:
		case Keys.Next | Keys.Control:
		{
			TreeNode treeNode = _caretNode;
			TreeNode treeNode2 = null;
			int num = base.VisibleCount - 1;
			while (num >= 0 && treeNode != null)
			{
				treeNode2 = treeNode;
				treeNode = treeNode.NextVisibleNode;
				num--;
			}
			if (treeNode2 != null)
			{
				_caretNode = treeNode2;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode2;
						SelectNode(treeNode2, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.End:
		case Keys.End | Keys.Shift:
		case Keys.End | Keys.Control:
		{
			TreeNode treeNode8 = _caretNode;
			TreeNode treeNode9 = null;
			while (treeNode8 != null)
			{
				treeNode9 = treeNode8;
				treeNode8 = treeNode8.NextVisibleNode;
			}
			if (treeNode9 != null)
			{
				_caretNode = treeNode9;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode9;
						SelectNode(treeNode9, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.Home:
		case Keys.Home | Keys.Shift:
		case Keys.Home | Keys.Control:
		{
			TreeNode treeNode3 = _caretNode;
			TreeNode treeNode4 = null;
			while (treeNode3 != null)
			{
				treeNode4 = treeNode3;
				treeNode3 = treeNode3.PrevVisibleNode;
			}
			if (treeNode4 != null)
			{
				_caretNode = treeNode4;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode4;
						SelectNode(treeNode4, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.Left:
			if (_caretNode != null)
			{
				if (!_caretNode.IsExpanded)
				{
					if (_caretNode.Parent != null)
					{
						TreeNode node = (_anchorNode = (_caretNode = _caretNode.Parent));
						DeselectAllNodes(bFireSelectionChanged: false);
						SelectNode(node, bFireSelectionChanged: true);
						Refresh();
					}
				}
				else
				{
					_caretNode.Collapse();
				}
			}
			e.Handled = true;
			break;
		case Keys.Up:
		case Keys.Up | Keys.Shift:
		case Keys.Up | Keys.Control:
		{
			TreeNode treeNode7 = ((_caretNode != null) ? _caretNode.PrevVisibleNode : null);
			if (treeNode7 != null)
			{
				_caretNode = treeNode7;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode7;
						SelectNode(treeNode7, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.Right:
			if (_caretNode != null && _caretNode.Nodes.Count > 0 && !_caretNode.IsExpanded)
			{
				_caretNode.Expand();
				TreeNode node2 = (_anchorNode = (_caretNode = _caretNode.Nodes[0]));
				DeselectAllNodes(bFireSelectionChanged: false);
				SelectNode(node2, bFireSelectionChanged: true);
				Refresh();
			}
			e.Handled = true;
			break;
		case Keys.Down:
		case Keys.Down | Keys.Shift:
		case Keys.Down | Keys.Control:
		{
			TreeNode treeNode10 = ((_caretNode != null) ? _caretNode.NextVisibleNode : null);
			if (treeNode10 != null)
			{
				_caretNode = treeNode10;
				if (!flag)
				{
					DeselectAllNodes(bFireSelectionChanged: false);
					if (flag2)
					{
						SelectNodes(GetNodeRange(_anchorNode, _caretNode, bVisibleOnly: true), bFireSelectionChanged: true);
					}
					else
					{
						_anchorNode = treeNode10;
						SelectNode(treeNode10, bFireSelectionChanged: true);
					}
				}
				Refresh();
			}
			e.Handled = true;
			break;
		}
		case Keys.Apps:
		{
			TreeNode caretNode3 = _caretNode;
			if (caretNode3 != null)
			{
				Point point = default(Point);
				point.X = caretNode3.Bounds.X + caretNode3.Bounds.Width / 2;
				point.Y = caretNode3.Bounds.Y + caretNode3.Bounds.Height / 2;
				Point position = point;
				OnTriggerContextMenu(new TreeViewExContextMenuEventArgs(position, caretNode3));
			}
			break;
		}
		case Keys.F2:
			if (base.LabelEdit && _caretNode != null)
			{
				_caretNode.BeginEdit();
			}
			e.Handled = true;
			break;
		case Keys.Space | Keys.Control:
			if (base.CheckBoxes && _caretNode != null)
			{
				bool @checked = !_caretNode.Checked;
				foreach (TreeNode key in _selectedNodes.Keys)
				{
					key.Checked = @checked;
				}
				Refresh();
			}
			e.Handled = true;
			break;
		case Keys.Add | Keys.Control:
			ExpandAll();
			e.Handled = true;
			break;
		case Keys.Subtract | Keys.Control:
		{
			TreeNode caretNode = _caretNode;
			TreeNode caretNode2 = null;
			while (caretNode != null)
			{
				caretNode2 = caretNode;
				caretNode = caretNode.Parent;
			}
			_caretNode = caretNode2;
			CollapseAll();
			e.Handled = true;
			break;
		}
		}
		if (_caretNode != null)
		{
			_caretNode.EnsureVisible();
		}
		base.OnKeyDown(e);
	}

	protected override void OnLostFocus(EventArgs e)
	{
		base.OnLostFocus(e);
		Refresh();
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		if (e.Button == MouseButtons.Left || e.Button == MouseButtons.Right)
		{
			TreeNode nodeAt = GetNodeAt(e.X, e.Y);
			if (nodeAt != _clickNode)
			{
				_clickNode = nodeAt;
				Refresh();
			}
		}
		base.OnMouseDown(e);
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		if (_clickNode != null)
		{
			_clickNode = null;
			Refresh();
		}
		base.OnMouseMove(e);
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		if (_clickNode != null)
		{
			if (_doLabelEditOnMouseUp && e.Button == MouseButtons.Left)
			{
				if (_clickNode.Bounds.Contains(new Point(e.X, e.Y)))
				{
					_clickNode.BeginEdit();
				}
			}
			else if (e.Button == MouseButtons.Right)
			{
				Point position = new Point(e.X, e.Y);
				OnTriggerContextMenu(new TreeViewExContextMenuEventArgs(position, _clickNode));
			}
			_clickNode = null;
			Refresh();
		}
		_doLabelEditOnMouseUp = false;
		base.OnMouseUp(e);
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		if (_anchorNode != null && _anchorNode.TreeView == null)
		{
			_anchorNode = null;
		}
		if (_caretNode != null && _caretNode.TreeView == null)
		{
			_caretNode = null;
		}
		if (_clickNode != null && _clickNode.TreeView == null)
		{
			_clickNode = null;
		}
		TreeNode[] selectedNodes = SelectedNodes;
		foreach (TreeNode treeNode in selectedNodes)
		{
			if (treeNode != null && treeNode.TreeView == null)
			{
				DeselectNode(treeNode, bFireSelectionChanged: true);
			}
		}
		_nPlusMinusWidth = (base.ShowPlusMinus ? (_internalImageList.ImageSize.Width + 2) : 0);
		_nCheckBoxWidth = (base.CheckBoxes ? (_internalImageList.ImageSize.Width + 2) : 0);
		_nImageWidth = ((base.ImageList != null) ? (base.ImageList.ImageSize.Width + 2) : 0);
		for (TreeNode nextVisibleNode = base.TopNode; nextVisibleNode != null; nextVisibleNode = nextVisibleNode.NextVisibleNode)
		{
			DrawBackground(e.Graphics, nextVisibleNode);
			DrawLines(e.Graphics, nextVisibleNode);
			DrawPlusMinus(e.Graphics, nextVisibleNode);
			DrawCheckBox(e.Graphics, nextVisibleNode);
			DrawImage(e.Graphics, nextVisibleNode);
			DrawText(e.Graphics, nextVisibleNode);
		}
	}

	protected virtual void OnTriggerContextMenu(TreeViewExContextMenuEventArgs e)
	{
		if (_ehTriggerContextMenu != null)
		{
			object[] args = new object[2] { this, e };
			_ehTriggerContextMenu.Invoke(args);
		}
	}

	private void SelectNode(TreeNode node, bool bFireSelectionChanged)
	{
		TreeViewExCancelEventArgs treeViewExCancelEventArgs = new TreeViewExCancelEventArgs(node, bSelect: true);
		if (_ehBeforeSelectEx != null)
		{
			object[] args = new object[2] { this, treeViewExCancelEventArgs };
			_ehBeforeSelectEx.Invoke(args);
		}
		if (!treeViewExCancelEventArgs.Cancel)
		{
			if (node == null)
			{
				_selectedNodes.Clear();
			}
			else
			{
				_selectedNodes[node] = node;
			}
			new TreeViewExEventArgs(node, bSelect: true);
			if (_ehAfterSelectEx != null)
			{
				object[] args2 = new object[2] { this, treeViewExCancelEventArgs };
				_ehAfterSelectEx.Invoke(args2);
			}
			if (bFireSelectionChanged && _ehSelectionChanged != null)
			{
				object[] args3 = new object[2]
				{
					this,
					EventArgs.Empty
				};
				_ehSelectionChanged.Invoke(args3);
			}
		}
	}

	private void SelectNodes(TreeNode[] nodes, bool bFireSelectionChanged)
	{
		foreach (TreeNode node in nodes)
		{
			SelectNode(node, bFireSelectionChanged: false);
		}
		if (bFireSelectionChanged && _ehSelectionChanged != null)
		{
			object[] args = new object[2]
			{
				this,
				EventArgs.Empty
			};
			_ehSelectionChanged.Invoke(args);
		}
	}

	private void ToggleNodeSelection(TreeNode node)
	{
		if (IsNodeSelected(node))
		{
			DeselectNode(node, bFireSelectionChanged: true);
		}
		else
		{
			SelectNode(node, bFireSelectionChanged: true);
		}
	}
}
