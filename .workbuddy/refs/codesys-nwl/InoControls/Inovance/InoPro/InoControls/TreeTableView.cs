using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Windows.Automation.Provider;
using System.Windows.Forms;
using Inovance.InoPro.InoControls.Collections;
using Inovance.InoPro.InoControls.MessageBoxes;
using Inovance.InoPro.InoLog;
using _3S.CoDeSys.ControlsContrib.Common;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class TreeTableView : UserControl
{
	private class ColumnAttributes
	{
		private bool _bEditable = true;

		private ITreeTableViewEditor _editor;

		private int _nCachedWidth = -1;

		private int _nCachedX = -1;

		private ITreeTableViewRenderer _renderer;

		public int CachedWidth
		{
			get
			{
				return _nCachedWidth;
			}
			set
			{
				_nCachedWidth = value;
			}
		}

		public int CachedX
		{
			get
			{
				return _nCachedX;
			}
			set
			{
				_nCachedX = value;
			}
		}

		public bool Editable
		{
			get
			{
				return _bEditable;
			}
			set
			{
				_bEditable = value;
			}
		}

		public ITreeTableViewEditor Editor
		{
			get
			{
				return _editor;
			}
			set
			{
				_editor = value;
			}
		}

		public ITreeTableViewRenderer Renderer
		{
			get
			{
				return _renderer;
			}
			set
			{
				_renderer = value;
			}
		}
	}

	private class ColumnIndexMapper
	{
		private ITreeTableModel _model;

		private int[] _modelIndices;

		private int[] _viewIndices;

		public ColumnIndexMapper(ITreeTableModel model)
		{
			_model = model;
			int num = ((_model != null) ? _model.ColumnCount : 0);
			_viewIndices = new int[num];
			_modelIndices = new int[num];
			for (int i = 0; i < num; i++)
			{
				_viewIndices[i] = i;
				_modelIndices[i] = i;
			}
		}

		public int GetModelIndex(int viewColumnIndex)
		{
			if (_model == null)
			{
				return viewColumnIndex;
			}
			if (viewColumnIndex >= _modelIndices.Length)
			{
				return -1;
			}
			return _modelIndices[viewColumnIndex];
		}

		public int GetViewIndex(int modelColumnIndex)
		{
			if (_model == null)
			{
				return modelColumnIndex;
			}
			return _viewIndices[modelColumnIndex];
		}

		public void SetViewIndex(int modelColumnIndex, int viewColumnIndex)
		{
			_viewIndices[modelColumnIndex] = viewColumnIndex;
			_modelIndices[viewColumnIndex] = modelColumnIndex;
		}
	}

	private class DelayedEndEditErrorHandler
	{
		private ITreeTableViewEditor _editor;

		private Exception _ex;

		private TreeTableView _view;

		public DelayedEndEditErrorHandler(TreeTableView view, ITreeTableViewEditor editor, Exception ex)
		{
			_view = view;
			_editor = editor;
			_ex = ex;
		}

		public void Handle()
		{
			_view._bInEndEdit = false;
			_view.EndEdit(bCancel: true, bWillReopenImmediately: true);
			DisplayMessage.Error(_ex.Message);
			if (_view._focusedNode != null && _view._nFocusedModelColumnIndex >= 0 && !_editor.OneClickEdit(_view._focusedNode, _view._nFocusedModelColumnIndex))
			{
				_view.BeginEdit(_view._focusedNode, _view._nFocusedModelColumnIndex);
				return;
			}
			TreeTableViewEditEventArgs e = new TreeTableViewEditEventArgs(_view._focusedNode, _view._nFocusedModelColumnIndex, null);
			_view.OnAfterEditCancelled(e);
		}
	}

	private class DelayedMoveColumnHandler
	{
		private TreeTableView _view;

		private int _viewColumnIndex;

		private int _viewColumnIndexTarget;

		public DelayedMoveColumnHandler(TreeTableView view, int viewColumnIndex, int viewColumnIndexTarget)
		{
			_view = view;
			_viewColumnIndex = viewColumnIndex;
			_viewColumnIndexTarget = viewColumnIndexTarget;
		}

		public void Handle()
		{
			try
			{
				_view.BeginUpdate();
				ColumnHeader value = _view._listView.Columns[_viewColumnIndex];
				_view._listView.Columns.RemoveAt(_viewColumnIndex);
				if (_viewColumnIndexTarget > _viewColumnIndex)
				{
					_viewColumnIndexTarget--;
				}
				_view._listView.Columns.Insert(_viewColumnIndexTarget, value);
				for (int i = 0; i < _view._listView.Columns.Count; i++)
				{
					value = _view._listView.Columns[i];
					int modelColumnIndex = (int)value.Tag;
					_view._columnIndexMapper.SetViewIndex(modelColumnIndex, i);
				}
				_view.InvalidateCachedColumnInfo();
			}
			finally
			{
				_view.EndUpdate();
			}
		}
	}

	private struct HDITEM
	{
		public int mask;

		public int cxy;

		[MarshalAs(UnmanagedType.LPTStr)]
		public string pszText;

		public IntPtr hbm;

		public int cchTextMax;

		public int fmt;

		public int lParam;

		public int iImage;

		public int iOrder;
	}

	private interface IListViewItemList
	{
		int Count { get; }

		ListViewItem this[int nIndex] { get; }

		void Clear();

		int IndexOf(ListViewItem item);

		void Insert(int nIndex, ListViewItem item);

		void InsertRange(int nIndex, IList<ListViewItem> items);

		void Remove(ListViewItem item);

		void RemoveAt(int nIndex);

		void RemoveRange(int nIndex, int nLength);
	}

	private class InternalListView : ListView
	{
		private class HeaderWrapperToPreventLastColumnResizable : NativeWindow
		{
			private InternalListView _listview;

			public HeaderWrapperToPreventLastColumnResizable(IntPtr headerControl, InternalListView listView)
			{
				AssignHandle(headerControl);
				_listview = listView;
			}

			protected override void WndProc(ref Message m)
			{
				if (m.Msg == 132 && !_listview._treeTableView.LastColumnResizable)
				{
					_ = Cursor.Position.X;
					_ = Cursor.Position.Y;
					Point point = _listview.PointToClient(Cursor.Position);
					int num = 0;
					for (int i = 0; i < _listview.Columns.Count; i++)
					{
						num += _listview.Columns[i].Width;
					}
					if (point.X > num - 10 && point.X < num + 10)
					{
						m.Result = IntPtr.Zero;
						return;
					}
				}
				else if (m.Msg == 32 && !_listview._treeTableView.LastColumnResizable && BitHelper.LoWord((uint)(m.LParam.ToInt64() & 0xFFFFFFFFu)) == 0)
				{
					return;
				}
				base.WndProc(ref m);
			}
		}

		private struct NMHEADER
		{
			public NMHDR hdr;

			public int iItem;

			public int iButton;

			public IntPtr pitem;
		}

		private bool _disposed;

		private Control _editControl;

		private IntPtr _hwndHeaderControl;

		private IListViewItemList _itemList;

		private bool _scrolling;

		private ISelectedListViewItemList _selectedItemList;

		private HeaderWrapperToPreventLastColumnResizable _specialHeaderWrapper;

		private TreeTableView _treeTableView;

		private static readonly int HDN_FIRST;

		private static readonly int HDN_DIVIDERDBLCLICKA;

		private static readonly int HDN_DIVIDERDBLCLICKW;

		private static readonly int HDN_ENDDRAG;

		private static readonly int HDN_ITEMCLICK;

		private static readonly int HTHSCROLL;

		private static readonly int HTVSCROLL;

		private static readonly uint MOUSEEVENTF_LEFTDOWN;

		private static InternalListViewMessageFilter s_messageFilter;

		public Control EditControl => _editControl;

		public IListViewItemList ItemList => _itemList;

		[Obsolete("Use ItemList instead.", true)]
		public new ListViewItemCollection Items => base.Items;

		public ISelectedListViewItemList SelectedItemList => _selectedItemList;

		[Obsolete("Use SelectedItemList instead.", true)]
		public new SelectedListViewItemCollection SelectedItems => base.SelectedItems;

		public event MouseEventHandler ColumnRButtonClick;

		static InternalListView()
		{
			HDN_FIRST = -300;
			HDN_DIVIDERDBLCLICKA = HDN_FIRST - 5;
			HDN_DIVIDERDBLCLICKW = HDN_FIRST - 25;
			HDN_ENDDRAG = HDN_FIRST - 11;
			HDN_ITEMCLICK = -5;
			HTHSCROLL = 6;
			HTVSCROLL = 7;
			MOUSEEVENTF_LEFTDOWN = 2u;
			s_messageFilter = new InternalListViewMessageFilter();
			Application.AddMessageFilter(s_messageFilter);
		}

		public InternalListView(TreeTableView treeTableView)
		{
			_treeTableView = treeTableView;
			_itemList = new ListViewItemCollectionWrapper(this);
			_selectedItemList = new SelectedListViewItemCollectionWrapper(this);
			base.View = View.Details;
			base.LabelEdit = false;
			base.FullRowSelect = true;
			AllowDrop = true;
			base.SmallImageList = new ImageList();
			SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
			SetStyle(ControlStyles.DoubleBuffer, value: true);
			SetStyle(ControlStyles.UserPaint, value: true);
		}

		public void CloseEditControl()
		{
			if (_editControl != null)
			{
				Focus();
				base.Controls.Remove(_editControl);
				_editControl.Leave -= OnEditControlLeave;
				_editControl.KeyDown -= OnEditControlKeyDown;
				RegisterChildControlsToEvents(_editControl.Controls, bRegister: false);
				_editControl.Dispose();
				_editControl = null;
			}
		}

		protected override void Dispose(bool disposing)
		{
			s_messageFilter.Remove(this);
			if (base.IsHandleCreated)
			{
				User32.SendMessage(base.Handle, 2, 0u, 0u);
			}
			_disposed = true;
			base.Dispose(disposing);
		}

		internal Rectangle GetBounds(ListViewItem item)
		{
			try
			{
				if (base.VirtualMode)
				{
					int num = ItemList.IndexOf(item);
					int num2 = ItemList.IndexOf(base.TopItem);
					if (num >= 0 && num2 >= 0)
					{
						int top = GetItemRect(num2).Top;
						int num3 = GetItemRect(num).Height;
						return new Rectangle(0, (num - num2) * num3 + top, base.Width, num3);
					}
					return Rectangle.Empty;
				}
				return item.Bounds;
			}
			catch (ArgumentException)
			{
				return Rectangle.Empty;
			}
		}

		[DllImport("user32.dll")]
		private static extern void mouse_event(uint dwFlags, uint dx, uint dy, uint dwData, UIntPtr dwExtraInfo);

		protected override void OnColumnReordered(ColumnReorderedEventArgs e)
		{
			base.OnColumnReordered(e);
			_treeTableView.HandleColumnReordered();
		}

		private void OnEditControlKeyDown(object sender, KeyEventArgs e)
		{
			if (_editControl == null)
			{
				return;
			}
			ushort keyState = User32.GetKeyState(17);
			switch (e.KeyCode)
			{
			case Keys.Escape:
				if (_treeTableView.HookEscape())
				{
					e.Handled = true;
				}
				break;
			case Keys.Return:
				if ((keyState & 0x8000) == 0 && _treeTableView.HookReturn())
				{
					e.Handled = true;
				}
				break;
			}
		}

		private void OnEditControlLeave(object sender, EventArgs e)
		{
			Form form = null;
			if (_editControl != null)
			{
				for (Control control = _editControl.Parent; control != null; control = control.Parent)
				{
					if (control is Form)
					{
						form = (Form)control;
						break;
					}
				}
			}
			if (_editControl != null && !_editControl.Focused && !_editControl.ContainsFocus && Form.ActiveForm == form)
			{
				_treeTableView.HandleEditControlLostFocus();
			}
		}

		protected override void OnHandleCreated(EventArgs e)
		{
			base.OnHandleCreated(e);
			s_messageFilter.Add(this);
			_hwndHeaderControl = new IntPtr(User32.SendMessage(base.Handle, 4127, 0u, 0u));
			if (_hwndHeaderControl != IntPtr.Zero && !_treeTableView.LastColumnResizable)
			{
				_specialHeaderWrapper = new HeaderWrapperToPreventLastColumnResizable(_hwndHeaderControl, this);
			}
		}

		protected override void OnHandleDestroyed(EventArgs e)
		{
			if (_specialHeaderWrapper != null)
			{
				_specialHeaderWrapper.ReleaseHandle();
				_specialHeaderWrapper = null;
			}
			s_messageFilter.Remove(this);
			base.OnHandleDestroyed(e);
		}

		protected override void OnLeave(EventArgs e)
		{
			base.OnLeave(e);
			if (_editControl != null)
			{
				_treeTableView.HandleEditControlLostFocus();
			}
		}

		protected override void OnPaint(PaintEventArgs e)
		{
			if (!_treeTableView.InUpdate)
			{
				_treeTableView.HandlePaint(e);
				base.OnPaint(e);
			}
		}

		protected override void OnSearchForVirtualItem(SearchForVirtualItemEventArgs e)
		{
			base.OnSearchForVirtualItem(e);
			string value = e.Text.ToLower();
			for (int i = e.StartIndex; i < ItemList.Count; i++)
			{
				if (ItemList[i].SubItems[0].Text.ToLower().StartsWith(value))
				{
					e.Index = i;
					break;
				}
			}
			for (int j = 0; j < e.StartIndex; j++)
			{
				if (ItemList[j].SubItems[0].Text.ToLower().StartsWith(value))
				{
					e.Index = j;
					break;
				}
			}
		}

		protected override void OnSelectedIndexChanged(EventArgs e)
		{
			_selectedItemList.Invalidate();
			base.OnSelectedIndexChanged(e);
		}

		protected override void OnVirtualItemsSelectionRangeChanged(ListViewVirtualItemsSelectionRangeChangedEventArgs e)
		{
			_selectedItemList.Invalidate();
			base.OnVirtualItemsSelectionRangeChanged(e);
		}

		public void OpenEditControl(Control editControl)
		{
			if (_editControl != null || editControl == null)
			{
				return;
			}
			_editControl = editControl;
			_editControl.Visible = true;
			base.Controls.Add(_editControl);
			_editControl.Focus();
			foreach (Control control in _editControl.Controls)
			{
				if (control is ComboBox || control is TextBoxBase)
				{
					control.Focus();
					break;
				}
			}
			_editControl.Leave += OnEditControlLeave;
			_editControl.KeyDown += OnEditControlKeyDown;
			RegisterChildControlsToEvents(_editControl.Controls, bRegister: true);
		}

		public bool PreFilterMessage(ref Message m)
		{
			if (_treeTableView.IsDisposed)
			{
				return false;
			}
			bool flag = false;
			try
			{
				IntPtr hWnd = m.HWnd;
				while (hWnd != IntPtr.Zero)
				{
					if (hWnd == _treeTableView.Handle)
					{
						flag = true;
						break;
					}
					hWnd = User32.GetParent(hWnd);
				}
			}
			catch
			{
				return false;
			}
			if (flag)
			{
				if (m.Msg == 256)
				{
					Keys keys = (Keys)m.WParam.ToInt64();
					ushort keyState = User32.GetKeyState(17);
					switch (keys)
					{
					case Keys.Return:
						if ((keyState & 0x8000) == 0)
						{
							return _treeTableView.HookReturn();
						}
						return false;
					case Keys.Escape:
						return _treeTableView.HookEscape();
					}
				}
				else if (m.Msg == 522)
				{
					return _treeTableView.HookMouseWheel();
				}
			}
			return false;
		}

		private void RegisterChildControlsToEvents(ControlCollection controls, bool bRegister)
		{
			foreach (Control control in controls)
			{
				if (bRegister)
				{
					control.Leave += OnEditControlLeave;
					control.KeyDown += OnEditControlKeyDown;
				}
				else
				{
					control.Leave -= OnEditControlLeave;
					control.KeyDown -= OnEditControlKeyDown;
				}
				RegisterChildControlsToEvents(control.Controls, bRegister);
			}
		}

		public void SetVirtualMode(bool bVirtualMode)
		{
			if (bVirtualMode)
			{
				_itemList = new VirtualListViewItemList(this);
				_selectedItemList = new VirtualSelectedListViewItemList(this);
				base.VirtualMode = true;
			}
			else
			{
				_itemList = new ListViewItemCollectionWrapper(this);
				_selectedItemList = new SelectedListViewItemCollectionWrapper(this);
				base.VirtualMode = false;
			}
		}

		protected override void WndProc(ref Message m)
		{
			if (!_disposed)
			{
				if ((m.Msg == 513 || m.Msg == 519 || m.Msg == 516) && _treeTableView.ForceFocusOnClick && !Focused)
				{
					Focus();
				}
				if (_disposed)
				{
					return;
				}
				switch (m.Msg)
				{
				case 161:
				{
					int num4 = Cursor.Position.X;
					int num5 = Cursor.Position.Y;
					int num6 = User32.SendMessage(base.Handle, 132, 0u, (uint)((num5 << 16) | num4));
					if (m.LParam != IntPtr.Zero && (num6 == HTHSCROLL || num6 == HTVSCROLL))
					{
						_scrolling = true;
					}
					break;
				}
				case 256:
				{
					int scrollPosition = NativeMethods.GetScrollPosition(this, horizontalBar: true);
					int scrollPosition2 = NativeMethods.GetScrollPosition(this, horizontalBar: false);
					if (_treeTableView.HookKeyDown((Keys)(int)m.WParam))
					{
						return;
					}
					base.WndProc(ref m);
					if (!base.IsDisposed)
					{
						int scrollPosition3 = NativeMethods.GetScrollPosition(this, horizontalBar: true);
						int scrollPosition4 = NativeMethods.GetScrollPosition(this, horizontalBar: false);
						if (scrollPosition != scrollPosition3 || scrollPosition2 != scrollPosition4)
						{
							_treeTableView.HookMouseWheel();
						}
					}
					return;
				}
				case 258:
					if (_treeTableView.HookChar((char)(int)m.WParam))
					{
						return;
					}
					break;
				case 15:
				case 791:
				case 792:
					if (_treeTableView.InUpdate)
					{
						DefWndProc(ref m);
						return;
					}
					break;
				case 78:
				{
					NMHDR nMHDR = (NMHDR)Marshal.PtrToStructure(m.LParam, typeof(NMHDR));
					if (!(nMHDR.hwndFrom == _hwndHeaderControl))
					{
						break;
					}
					if (nMHDR.code == HDN_DIVIDERDBLCLICKA || nMHDR.code == HDN_DIVIDERDBLCLICKW)
					{
						NMHEADER nMHEADER = (NMHEADER)Marshal.PtrToStructure(m.LParam, typeof(NMHEADER));
						_treeTableView.HookColumnHeaderDoubleClick(_treeTableView.GetModelColumnIndex(nMHEADER.iItem));
						return;
					}
					if (nMHDR.code == HDN_ITEMCLICK)
					{
						if (this.ColumnRButtonClick != null)
						{
							MouseEventArgs e = new MouseEventArgs(MouseButtons.Right, 1, Control.MousePosition.X, Control.MousePosition.Y, 0);
							this.ColumnRButtonClick(this, e);
							return;
						}
					}
					else if (nMHDR.code == HDN_ENDDRAG)
					{
						NMHEADER nMHEADER2 = (NMHEADER)Marshal.PtrToStructure(m.LParam, typeof(NMHEADER));
						_treeTableView.HookColumnHeaderEndDrag(nMHEADER2.iItem);
						m.Result = (IntPtr)1;
						return;
					}
					break;
				}
				case 513:
					if (_treeTableView.HookLButtonDown(PointToClient(Control.MousePosition)))
					{
						return;
					}
					break;
				case 515:
					if (_treeTableView.HookLButtonDblClk(PointToClient(Control.MousePosition)))
					{
						return;
					}
					break;
				case 516:
					if (_treeTableView.HookRButtonDown(PointToClient(Control.MousePosition)))
					{
						return;
					}
					break;
				case 276:
				case 277:
					if (_treeTableView.HookScroll())
					{
						return;
					}
					break;
				case 533:
				{
					int num = Cursor.Position.X;
					int num2 = Cursor.Position.Y;
					int num3 = User32.SendMessage(base.Handle, 132, 0u, (uint)((num2 << 16) | num));
					if (!(m.LParam != IntPtr.Zero) || (num3 != HTHSCROLL && num3 != HTVSCROLL))
					{
						if (_scrolling)
						{
							_scrolling = false;
							if (Control.MouseButtons == MouseButtons.Left && (num3 == HTHSCROLL || num3 == HTVSCROLL))
							{
								mouse_event(MOUSEEVENTF_LEFTDOWN, (uint)num, (uint)num2, 0u, UIntPtr.Zero);
							}
						}
					}
					else
					{
						_scrolling = true;
					}
					break;
				}
				}
				base.WndProc(ref m);
			}
			else
			{
				base.WndProc(ref m);
			}
		}
	}

	private class InternalListViewMessageFilter : IMessageFilter
	{
		private LList<InternalListView> _views = new LList<InternalListView>();

		internal void Add(InternalListView view)
		{
			_views.Add(view);
		}

		public bool PreFilterMessage(ref Message m)
		{
			int num = _views.Count - 1;
			bool flag = false;
			while (!flag && num >= 0)
			{
				flag = _views[num].PreFilterMessage(ref m);
				if (!flag)
				{
					num--;
				}
			}
			return flag;
		}

		internal void Remove(InternalListView view)
		{
			_views.Remove(view);
		}
	}

	private interface ISelectedListViewItemList
	{
		int Count { get; }

		ListViewItem this[int nIndex] { get; }

		bool Contains(ListViewItem item);

		void CopyTo(ListViewItem[] items, int nIndex);

		void Invalidate();
	}

	private class ListViewItemCollectionWrapper : IListViewItemList
	{
		private ListView _listView;

		public int Count => _listView.Items.Count;

		public ListViewItem this[int nIndex] => _listView.Items[nIndex];

		internal ListViewItemCollectionWrapper(ListView listView)
		{
			if (listView == null)
			{
				throw new ArgumentNullException("listView");
			}
			_listView = listView;
		}

		public void Clear()
		{
			_listView.Items.Clear();
		}

		public int IndexOf(ListViewItem item)
		{
			return item?.Index ?? (-1);
		}

		public void Insert(int nIndex, ListViewItem item)
		{
			_listView.Items.Insert(nIndex, item);
		}

		public void InsertRange(int nIndex, IList<ListViewItem> items)
		{
			foreach (ListViewItem item in items)
			{
				_listView.Items.Insert(nIndex++, item);
			}
		}

		public void Remove(ListViewItem item)
		{
			_listView.Items.Remove(item);
		}

		public void RemoveAt(int nIndex)
		{
			_listView.Items.RemoveAt(nIndex);
		}

		public void RemoveRange(int nIndex, int nLength)
		{
			for (int i = 0; i < nLength; i++)
			{
				_listView.Items.RemoveAt(nIndex);
			}
		}
	}

	private class SelectedListViewItemCollectionWrapper : ISelectedListViewItemList
	{
		private ListView _listView;

		public int Count => _listView.SelectedItems.Count;

		public ListViewItem this[int nIndex] => _listView.SelectedItems[nIndex];

		internal SelectedListViewItemCollectionWrapper(ListView listView)
		{
			if (listView == null)
			{
				throw new ArgumentNullException("listView");
			}
			_listView = listView;
		}

		public bool Contains(ListViewItem item)
		{
			return item?.Selected ?? false;
		}

		public void CopyTo(ListViewItem[] items, int nIndex)
		{
			_listView.SelectedItems.CopyTo(items, nIndex);
		}

		public void Invalidate()
		{
		}
	}

	public struct UpdateHandleImpl : IDisposable
	{
		private readonly TreeTableView _view;

		internal UpdateHandleImpl(TreeTableView view)
		{
			_view = view;
		}

		public void Dispose()
		{
			_view.EndUpdate();
		}
	}

	private class VirtualListViewItemList : IListViewItemList
	{
		private LList<ListViewItem> _items = new LList<ListViewItem>();

		private ListView _listView;

		public int Count => _items.Count;

		public ListViewItem this[int nIndex] => _items[nIndex];

		internal VirtualListViewItemList(ListView listView)
		{
			if (listView == null)
			{
				throw new ArgumentNullException("listView");
			}
			_listView = listView;
			_listView.RetrieveVirtualItem += OnRetrieveVirtualItem;
		}

		public void Clear()
		{
			_items.Clear();
			_listView.VirtualListSize = 0;
			_listView.Update();
		}

		public int IndexOf(ListViewItem item)
		{
			if (item == null)
			{
				return -1;
			}
			if (item.Index >= 0 && item.Index < _items.Count && _items[item.Index] == item)
			{
				return item.Index;
			}
			return _items.IndexOf(item);
		}

		public void Insert(int nIndex, ListViewItem item)
		{
			_items.Insert(nIndex, item);
			_listView.VirtualListSize = _items.Count;
			_listView.Update();
		}

		public void InsertRange(int nIndex, IList<ListViewItem> items)
		{
			_items.InsertRange(nIndex, items);
			_listView.VirtualListSize = _items.Count;
			_listView.Update();
		}

		private void OnRetrieveVirtualItem(object sender, RetrieveVirtualItemEventArgs e)
		{
			if (e.ItemIndex >= 0 && e.ItemIndex < _items.Count)
			{
				e.Item = _items[e.ItemIndex];
				int num = _listView.Columns.Count - e.Item.SubItems.Count;
				for (int i = 0; i < num; i++)
				{
					e.Item.SubItems.Add(string.Empty);
				}
			}
		}

		public void Remove(ListViewItem item)
		{
			_items.Remove(item);
			_listView.VirtualListSize = _items.Count;
			_listView.Update();
		}

		public void RemoveAt(int nIndex)
		{
			_items.RemoveAt(nIndex);
			_listView.VirtualListSize = _items.Count;
			_listView.Update();
		}

		public void RemoveRange(int nIndex, int nLength)
		{
			for (int i = 0; i < nLength; i++)
			{
				if (nIndex >= _items.Count)
				{
					break;
				}
				if (_items[nIndex].Index < _items.Count && _items[nIndex].Selected)
				{
					_items[nIndex].Selected = false;
				}
			}
			for (int j = 0; j < nLength; j++)
			{
				if (nIndex >= _items.Count)
				{
					break;
				}
				_items.RemoveAt(nIndex);
			}
			_listView.VirtualListSize = _items.Count;
			_listView.Update();
		}
	}

	private class VirtualSelectedListViewItemList : ISelectedListViewItemList
	{
		private InternalListView _listView;

		private LList<ListViewItem> _selectedItemList;

		private LDictionary<ListViewItem, object> _selectedItemSet;

		public int Count
		{
			get
			{
				Refresh();
				return _selectedItemList.Count;
			}
		}

		public ListViewItem this[int nIndex]
		{
			get
			{
				Refresh();
				return _selectedItemList[nIndex];
			}
		}

		internal VirtualSelectedListViewItemList(InternalListView listView)
		{
			if (listView == null)
			{
				throw new ArgumentNullException("listView");
			}
			_listView = listView;
		}

		public bool Contains(ListViewItem item)
		{
			Refresh();
			return _selectedItemSet.ContainsKey(item);
		}

		public void CopyTo(ListViewItem[] items, int nIndex)
		{
			Refresh();
			_selectedItemList.CopyTo(items, nIndex);
		}

		public void Invalidate()
		{
			_selectedItemList = null;
			_selectedItemSet = null;
		}

		private void Refresh()
		{
			if (_selectedItemList != null && _selectedItemSet != null)
			{
				return;
			}
			_selectedItemList = new LList<ListViewItem>();
			_selectedItemSet = new LDictionary<ListViewItem, object>();
			foreach (int selectedIndex in _listView.SelectedIndices)
			{
				if (selectedIndex >= 0 && selectedIndex < _listView.ItemList.Count)
				{
					ListViewItem listViewItem = _listView.ItemList[selectedIndex];
					_selectedItemList.Add(listViewItem);
					_selectedItemSet[listViewItem] = null;
				}
			}
		}
	}

	private Brush _backgroundBrush;

	private bool _bAutoRestoreSelection;

	private bool _bDoNotShrinkAutomatically;

	private bool _bFocusedColumnChanged;

	private bool _bForceFocusOnClick;

	private bool _bGridLines;

	private bool _bHandleDestroyed;

	private bool _bHovered;

	private bool _bImmediateEdit;

	private bool _bInAdjustColumnWidths;

	private bool _bInBeginEdit;

	private bool _bInEndEdit;

	private bool _bKeepColumnWidthsAdjusted;

	private bool _bNoSearchStrings;

	private bool _bOnlyWhenFocused;

	private bool _bOpenEditOnDblClk;

	private bool _bQueueFocusedColumnChanged;

	private bool _bQueueScroll;

	private bool _bQueueSelectionChanged;

	private bool _bReadOnly;

	private bool _bSelectionChanged;

	private bool _bShowLines = true;

	private bool _bShowPlusMinus = true;

	private bool _bShowRootLines = true;

	private bool _bWindowInFront;

	private ColumnAttributes[] _columnAttributes = new ColumnAttributes[0];

	private ColumnIndexMapper _columnIndexMapper = new ColumnIndexMapper(null);

	private Point _currentHoverPosition = Point.Empty;

	private Point _currentMousePosition = Point.Empty;

	private DelayedEndEditErrorHandler _delayedEndEditorErrorHandler;

	private DelayedMoveColumnHandler _delayedMoveColumnHandler;

	private TreeTableViewNode _focusedNode;

	private LDictionary<Point, bool> _hasLevelAfterNodeCache = new LDictionary<Point, bool>();

	private LDictionary<Point, bool> _hasLevelBeforeNodeCache = new LDictionary<Point, bool>();

	private long _hoverStartTicks;

	private LHashSet<ITreeTableNode> _hsStoredExpandedNodes = new LHashSet<ITreeTableNode>();

	private LHashSet<ITreeTableNode> _hsStoredSelectedNodes = new LHashSet<ITreeTableNode>();

	private int _iBeginSelect;

	private int _iStoredTopNodeIndex;

	private bool _lastColumnResizable = true;

	private InternalListView _listView;

	private ITreeTableModel _model;

	private LDictionary<ITreeTableNode, TreeTableViewNode> _modelToNode = new LDictionary<ITreeTableNode, TreeTableViewNode>();

	private long _nDelayAutoScroll = -1L;

	private long _nDelayBeginEdit = -1L;

	private int _nFocusedModelColumnIndex = -1;

	private int _nIndent = 20;

	private TreeTableViewNodeCollection _nodes;

	private LDictionary<TreeTableViewNode, ITreeTableNode> _nodeToModel = new LDictionary<TreeTableViewNode, ITreeTableNode>();

	private int _nUpdateCount;

	private Rectangle _rectDelayBeginEdit = Rectangle.Empty;

	private SelectedTreeTableViewNodeCollection _selNodes;

	private bool _toggleOnDblClk;

	private ToolTip _toolTip;

	private Rectangle _toolTipRectangle = Rectangle.Empty;

	private TreeTableViewNode _topNodeToPreserve;

	private TreeTableViewUiaProvider _uiaProvider;

	private IContainer components;

	private static readonly int HDF_BITMAP_ON_RIGHT;

	private static readonly int HDF_CENTER;

	private static readonly int HDF_LEFT;

	private static readonly int HDF_RIGHT;

	private static readonly int HDF_SORTDOWN;

	private static readonly int HDF_SORTUP;

	private static readonly int HDF_STRING;

	private static readonly int HDI_FORMAT;

	private static readonly int HDM_FIRST;

	private static readonly int HDM_SETITEM;

	private static readonly int LVM_FIRST;

	private static readonly int LVM_GETHEADER;

	private static Brush s_activeSelectionBrush;

	private static bool s_discovered;

	private static HashSet<object> s_treeViewEventListeners;

	private static Pen s_focusPen;

	private static Color s_gridLineColor;

	private static Pen s_gridLinePen;

	private static Brush s_inactiveSelectionBrush;

	private static Image s_minusImage;

	private static Image s_plusImage;

	private static Pen s_plusMinusLinePen;

	private static Timer s_timer;

	private int _minWidthOfNameColum = 50;

	private static int _minWidthColum;

	public bool LastColumnFixedToRight { get; set; }

	public bool AllowColumnReorder
	{
		get
		{
			return _listView.AllowColumnReorder;
		}
		set
		{
			if (value != AllowColumnReorder)
			{
				_listView.AllowColumnReorder = value;
				RebuildFromModel();
			}
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool AutoRestoreSelection
	{
		get
		{
			return _bAutoRestoreSelection;
		}
		set
		{
			_bAutoRestoreSelection = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public override Color BackColor
	{
		get
		{
			return base.BackColor;
		}
		set
		{
			base.BackColor = value;
			_listView.BackColor = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public new BorderStyle BorderStyle
	{
		get
		{
			return _listView.BorderStyle;
		}
		set
		{
			_listView.BorderStyle = value;
		}
	}

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public ListView.ColumnHeaderCollection Columns
	{
		get
		{
			if (AllowColumnReorder)
			{
				throw new InvalidOperationException("If AllowColumnReorder is true, you must use the Columns2 property instead.");
			}
			return ColumnsSortedByViewIndex;
		}
	}

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public ColumnHeaderCollection Columns2 => new ColumnHeaderCollection(this);

	internal ListView.ColumnHeaderCollection ColumnsSortedByViewIndex => _listView.Columns;

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool DoNotShrinkColumnsAutomatically
	{
		get
		{
			return _bDoNotShrinkAutomatically;
		}
		set
		{
			_bDoNotShrinkAutomatically = value;
		}
	}

	private ListViewItem FirstItemInView => _listView.TopItem;

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public TreeTableViewNode FocusedNode => _focusedNode;

	[Browsable(true)]
	public bool ForceFocusOnClick
	{
		get
		{
			return _bForceFocusOnClick;
		}
		set
		{
			_bForceFocusOnClick = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public override Color ForeColor
	{
		get
		{
			return _listView.ForeColor;
		}
		set
		{
			_listView.ForeColor = value;
		}
	}

	public static Color GridLineColor => s_gridLineColor;

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool GridLines
	{
		get
		{
			return _bGridLines;
		}
		set
		{
			if (value != _bGridLines)
			{
				_bGridLines = value;
				Repaint();
			}
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public ColumnHeaderStyle HeaderStyle
	{
		get
		{
			return _listView.HeaderStyle;
		}
		set
		{
			_listView.HeaderStyle = value;
		}
	}

	[DefaultValue(true)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool HideSelection
	{
		get
		{
			return _listView.HideSelection;
		}
		set
		{
			_listView.HideSelection = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool ImmediateEdit
	{
		get
		{
			return _bImmediateEdit;
		}
		set
		{
			_bImmediateEdit = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public int Indent
	{
		get
		{
			return _nIndent;
		}
		set
		{
			if (value != _nIndent)
			{
				_nIndent = value;
				Repaint();
			}
		}
	}

	internal bool InSelect => _iBeginSelect > 0;

	private bool InUpdate => _nUpdateCount > 0;

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool KeepColumnWidthsAdjusted
	{
		get
		{
			return _bKeepColumnWidthsAdjusted;
		}
		set
		{
			_bKeepColumnWidthsAdjusted = value;
			if (_bKeepColumnWidthsAdjusted)
			{
				AdjustColumnWidths();
			}
		}
	}

	[Browsable(false)]
	internal bool LastColumnResizable
	{
		get
		{
			return _lastColumnResizable;
		}
		set
		{
			_lastColumnResizable = value;
		}
	}

	private ListViewItem LastItemInView
	{
		get
		{
			if (_listView.TopItem == null)
			{
				return null;
			}
			int nIndex = _listView.ItemList.Count - 1;
			for (int i = _listView.ItemList.IndexOf(_listView.TopItem); i < _listView.ItemList.Count; i++)
			{
				if (_listView.GetBounds(_listView.ItemList[i]).Bottom > base.Height)
				{
					nIndex = Math.Max(i - 1, 0);
					break;
				}
			}
			return _listView.ItemList[nIndex];
		}
	}

	public ITreeTableModel Model
	{
		get
		{
			return _model;
		}
		set
		{
			if (_model != null)
			{
				_model.ColumnsChanged -= OnModelColumnsChanged;
				_model.Inserted -= OnModelInserted;
				_model.Removed -= OnModelRemoved;
				_model.StructureChanged -= OnModelStructureChanged;
				_model.Changed -= OnModelChanged;
			}
			_model = value;
			if (_model != null)
			{
				_model.ColumnsChanged += OnModelColumnsChanged;
				_model.Inserted += OnModelInserted;
				_model.Removed += OnModelRemoved;
				_model.StructureChanged += OnModelStructureChanged;
				_model.Changed += OnModelChanged;
			}
			if (_model is VirtualTreeTableModel)
			{
				_listView.SetVirtualMode(bVirtualMode: true);
			}
			else
			{
				_listView.SetVirtualMode(bVirtualMode: false);
			}
			RebuildFromModel();
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool MultiSelect
	{
		get
		{
			return _listView.MultiSelect;
		}
		set
		{
			_listView.MultiSelect = value;
			if (!value)
			{
				DeselectAll();
			}
		}
	}

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public TreeTableViewNodeCollection Nodes => _nodes;

	public bool NoSearchStrings
	{
		get
		{
			return _bNoSearchStrings;
		}
		set
		{
			_bNoSearchStrings = value;
		}
	}

	public bool OnlyWhenFocused
	{
		get
		{
			return _bOnlyWhenFocused;
		}
		set
		{
			_bOnlyWhenFocused = value;
		}
	}

	public bool OpenEditOnDblClk
	{
		get
		{
			return _bOpenEditOnDblClk;
		}
		set
		{
			_bOpenEditOnDblClk = value;
		}
	}

	private IRawElementProviderSimple Provider
	{
		get
		{
			if (_uiaProvider == null)
			{
				_uiaProvider = new TreeTableViewUiaProvider(this);
			}
			return _uiaProvider;
		}
	}

	public bool ReadOnly
	{
		get
		{
			return _bReadOnly;
		}
		set
		{
			_bReadOnly = value;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool Scrollable
	{
		get
		{
			return _listView.Scrollable;
		}
		set
		{
			_listView.Scrollable = value;
		}
	}

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public SelectedTreeTableViewNodeCollection SelectedNodes
	{
		get
		{
			if (_selNodes == null)
			{
				_selNodes = new SelectedTreeTableViewNodeCollection();
				ISelectedListViewItemList selectedItemList = _listView.SelectedItemList;
				ListViewItem[] array = new ListViewItem[selectedItemList.Count];
				selectedItemList.CopyTo(array, 0);
				ListViewItem[] array2 = array;
				foreach (ListViewItem item in array2)
				{
					TreeTableViewNode treeTableViewNode = Item2Node(item);
					if (treeTableViewNode != null)
					{
						_selNodes.AddSelection(treeTableViewNode);
					}
				}
			}
			return _selNodes;
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool ShowLines
	{
		get
		{
			return _bShowLines;
		}
		set
		{
			if (value != _bShowLines)
			{
				_bShowLines = value;
				Repaint();
			}
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool ShowPlusMinus
	{
		get
		{
			return _bShowPlusMinus;
		}
		set
		{
			if (value != _bShowPlusMinus)
			{
				_bShowPlusMinus = value;
				Repaint();
			}
		}
	}

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public bool ShowRootLines
	{
		get
		{
			return _bShowRootLines;
		}
		set
		{
			if (value != _bShowRootLines)
			{
				_bShowRootLines = value;
				Repaint();
			}
		}
	}

	public ImageList SmallImageList
	{
		get
		{
			return _listView.SmallImageList;
		}
		set
		{
			_listView.SmallImageList = value;
		}
	}

	public bool ToggleOnDblClk
	{
		get
		{
			return _toggleOnDblClk;
		}
		set
		{
			_toggleOnDblClk = value;
		}
	}

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public TreeTableViewNode TopNode
	{
		get
		{
			ListViewItem topItem = _listView.TopItem;
			return Item2Node(topItem);
		}
		set
		{
			ListViewItem listViewItem = Node2Item(value);
			ListViewItem topItem = _listView.TopItem;
			if (listViewItem != null && listViewItem != topItem && _listView.ItemList.Count > 0)
			{
				if (InUpdate)
				{
					_listView.EnsureVisible(_listView.ItemList.Count - 1);
				}
				_listView.TopItem = listViewItem;
			}
		}
	}

	public UpdateHandleImpl UpdateHandle => new UpdateHandleImpl(this);

	[Browsable(false)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)]
	public int VisibleRowCount => _listView.ItemList.Count;

	public event TreeTableViewEventHandler AfterCollapse;

	public event TreeTableViewEditEventHandler AfterEdit;

	public event TreeTableViewEditEventHandler AfterEditAccepted;

	public event TreeTableViewEditEventHandler AfterEditCancelled;

	public event TreeTableViewEventHandler AfterExpand;

	public event TreeTableViewCancelEventHandler BeforeCollapse;

	public event TreeTableViewEditEventHandler BeforeEdit;

	public event TreeTableViewCancelEventHandler BeforeExpand;

	public event ColumnClickEventHandler ColumnClick;

	public event ColumnClickEventHandler ColumnDblClick;

	public event MouseEventHandler ColumnRClick;

	public event EventHandler ColumnWidthChanged;

	public event ColumnWidthChangingEventHandler ColumnWidthChanging;

	public event EventHandler FocusedColumnChanged;

	public event EventHandler NodeActivate;

	public event TreeTableViewDragEventHandler NodeDrag;

	public new event EventHandler Scroll;

	public event EventHandler SelectionChanged;

	static TreeTableView()
	{
		HDF_BITMAP_ON_RIGHT = 4096;
		HDF_CENTER = 2;
		HDF_LEFT = 0;
		HDF_RIGHT = 1;
		HDF_SORTDOWN = 512;
		HDF_SORTUP = 1024;
		HDF_STRING = 16384;
		HDI_FORMAT = 4;
		HDM_FIRST = 4608;
		HDM_SETITEM = HDM_FIRST + 12;
		LVM_FIRST = 4096;
		LVM_GETHEADER = LVM_FIRST + 31;
		s_discovered = false;
		s_treeViewEventListeners = new HashSet<object>(IdentityComparer<object>.Instance);
		s_minusImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Minus.bmp", Point.Empty);
		s_plusImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Plus.bmp", Point.Empty);
		s_timer = new Timer();
		_minWidthColum = 20;
		s_timer.Interval = 50;
		s_timer.Enabled = true;
	}

	public TreeTableView()
	{
		_ = s_discovered;
		InitializeComponent();
		_nodes = new TreeTableViewNodeCollection(this);
		_nodes.Inserted += OnNodesInserted;
		_nodes.Removed += OnNodesRemoved;
		_nodes.Replaced += OnNodesReplaced;
		_nodes.Cleared += OnCleared;
		UpdateGdiObjects();
		_backgroundBrush = new SolidBrush(BackColor);
		_listView = new InternalListView(this);
		_listView.Dock = DockStyle.Fill;
		base.Controls.Add(_listView);
		BackColor = SystemColors.Window;
	}

	public void AdjustColumnWidth(int nModelColumnIndex, bool bConsiderHeaderText)
	{
		try
		{
			BeginUpdate();
			ITreeTableViewRenderer columnRenderer = GetColumnRenderer(nModelColumnIndex);
			int num = 0;
			long ticks = DateTime.Now.Ticks;
			if (bConsiderHeaderText)
			{
				num = 110 * System.Windows.Forms.TextRenderer.MeasureText(Columns2[nModelColumnIndex].Text, Font).Width / 100;
			}
			if (VisibleRowCount > 0)
			{
				using Graphics g = _listView.CreateGraphics();
				for (int i = 0; i < VisibleRowCount; i++)
				{
					if (DateTime.Now.Ticks - ticks > 30000000)
					{
						break;
					}
					TreeTableViewNode nodeAtRow = GetNodeAtRow(i);
					if (nModelColumnIndex >= 0 && nModelColumnIndex < nodeAtRow.CellValues.Count)
					{
						int preferredWidth = columnRenderer.GetPreferredWidth(nodeAtRow, nModelColumnIndex, g);
						if (GetViewColumnIndex(nModelColumnIndex) == 0)
						{
							int num2 = (ShowRootLines ? (nodeAtRow.Level + 1) : nodeAtRow.Level);
							num = Math.Max(num, preferredWidth + num2 * Indent);
						}
						else
						{
							num = Math.Max(num, preferredWidth);
						}
					}
				}
			}
			num += 16;
			if (_bDoNotShrinkAutomatically)
			{
				if (Columns2[nModelColumnIndex].Width < num)
				{
					Columns2[nModelColumnIndex].Width = num;
				}
			}
			else if (Columns2[nModelColumnIndex].Width != num)
			{
				Columns2[nModelColumnIndex].Width = num;
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	private void AdjustColumnWidths()
	{
		if (_nUpdateCount > 0 || _bInAdjustColumnWidths)
		{
			return;
		}
		try
		{
			_bInAdjustColumnWidths = true;
			BeginUpdate();
			for (int i = 0; i < Columns2.Count; i++)
			{
				AdjustColumnWidth(i, HeaderStyle > ColumnHeaderStyle.None);
			}
		}
		finally
		{
			EndUpdate();
			_bInAdjustColumnWidths = false;
		}
	}

	internal bool BeginCollapse(TreeTableViewNode node)
	{
		_topNodeToPreserve = TopNode;
		TreeTableViewCancelEventArgs treeTableViewCancelEventArgs = new TreeTableViewCancelEventArgs(node, TreeTableViewAction.Collapse);
		OnBeforeCollapse(treeTableViewCancelEventArgs);
		return !treeTableViewCancelEventArgs.Cancel;
	}

	internal bool BeginEdit(TreeTableViewNode node, int nModelColumnIndex)
	{
		return BeginEdit(node, nModelColumnIndex, '\0', 0L);
	}

	internal bool BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, long lPositionOffset)
	{
		return BeginEdit(node, nModelColumnIndex, cImmediate, lPositionOffset, onlyForSelection: false);
	}

	internal bool BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, long lPositionOffset, bool onlyForSelection)
	{
		if (_bInBeginEdit)
		{
			return false;
		}
		try
		{
			_bInBeginEdit = true;
			if (!EndEdit(bCancel: false))
			{
				return false;
			}
			if (onlyForSelection || (!_bReadOnly && IsColumnEditable(nModelColumnIndex) && IsCellEditable(node, nModelColumnIndex)))
			{
				InvokeListeningMethod("OnBeginEdit");
				GetColumnRenderer(nModelColumnIndex);
				ITreeTableViewEditor columnEditor = GetColumnEditor(nModelColumnIndex);
				TreeTableViewEditEventArgs treeTableViewEditEventArgs = new TreeTableViewEditEventArgs(node, nModelColumnIndex, node.CellValues[nModelColumnIndex]);
				OnBeforeEdit(treeTableViewEditEventArgs);
				if (treeTableViewEditEventArgs.Cancel)
				{
					return false;
				}
				bool bEditComplete = false;
				Control control = columnEditor.BeginEdit(node, nModelColumnIndex, cImmediate, ref bEditComplete);
				if (control != null)
				{
					_listView.OpenEditControl(control);
					if (lPositionOffset != 0L && columnEditor is ITreeTableViewEditor2)
					{
						((ITreeTableViewEditor2)columnEditor).SetPositionOffset(lPositionOffset, control);
					}
					if (bEditComplete)
					{
						EndEdit(bCancel: false);
					}
					return true;
				}
			}
			return false;
		}
		finally
		{
			_bInBeginEdit = false;
		}
	}

	internal bool BeginExpand(TreeTableViewNode node, bool bTriggerEvent)
	{
		_topNodeToPreserve = TopNode;
		if (bTriggerEvent)
		{
			TreeTableViewCancelEventArgs treeTableViewCancelEventArgs = new TreeTableViewCancelEventArgs(node, TreeTableViewAction.Expand);
			OnBeforeExpand(treeTableViewCancelEventArgs);
			if (treeTableViewCancelEventArgs.Cancel)
			{
				return false;
			}
		}
		ITreeTableNode modelNode = GetModelNode(node);
		if (modelNode != null && node.Nodes.Count == 1 && node.Nodes[0].CellValues.Placeholder)
		{
			try
			{
				BeginUpdate();
				int childCount = modelNode.ChildCount;
				node.Nodes.Clear();
				for (int i = 0; i < childCount; i++)
				{
					ITreeTableNode child = modelNode.GetChild(i);
					InsertModelNode(modelNode, i, child);
				}
			}
			finally
			{
				EndUpdate();
			}
		}
		return true;
	}

	internal void BeginSelect()
	{
		_iBeginSelect++;
	}

	public void BeginUpdate()
	{
		if (_nUpdateCount == 0)
		{
			_listView.BeginUpdate();
			BeginSelect();
		}
		_nUpdateCount++;
	}

	internal void CellValuesChanged(TreeTableViewNode node)
	{
		Repaint(node);
		UpdateIncrementalSearchStrings(node);
		if (_bKeepColumnWidthsAdjusted)
		{
			AdjustColumnWidths();
		}
	}

	public void Clear()
	{
		try
		{
			BeginUpdate();
			_listView.Columns.Clear();
			_listView.ItemList.Clear();
			_listView.SelectedItemList.Invalidate();
			Nodes.Clear();
		}
		finally
		{
			EndUpdate();
		}
	}

	public void CollapseAll()
	{
		try
		{
			BeginUpdate();
			IEnumerator enumerator = Nodes.GetEnumerator();
			while (enumerator.MoveNext())
			{
				((TreeTableViewNode)enumerator.Current).CollapseAll();
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	private void CollectEventListeners()
	{
		try
		{
			Type typeFromHandle = typeof(TreeTableView);
			string name = typeFromHandle.FullName.ToString();
			Assembly[] assemblies = AppDomain.CurrentDomain.GetAssemblies();
			foreach (Assembly assembly in assemblies)
			{
				if (typeFromHandle.Assembly.Equals(assembly))
				{
					continue;
				}
				Type type = assembly.GetType(name);
				if (!(type != null))
				{
					continue;
				}
				FieldInfo field = type.GetField("s_treeViewEventListeners", BindingFlags.Static | BindingFlags.NonPublic);
				if (!(field != null) || !(field.GetValue(type) is IEnumerable<object> enumerable))
				{
					continue;
				}
				foreach (object item in enumerable)
				{
					s_treeViewEventListeners.Add(item);
				}
			}
			s_discovered = true;
		}
		catch
		{
		}
	}

	private TreeTableViewNode DerivePreviousNode(IEnumerable<TreeTableViewNode> nodes)
	{
		using (IEnumerator<TreeTableViewNode> enumerator = nodes.GetEnumerator())
		{
			if (enumerator.MoveNext())
			{
				return enumerator.Current.PrevNode;
			}
		}
		return null;
	}

	public void DeselectAll()
	{
		try
		{
			BeginUpdate();
			ISelectedListViewItemList selectedItemList = _listView.SelectedItemList;
			ListViewItem[] array = new ListViewItem[selectedItemList.Count];
			selectedItemList.CopyTo(array, 0);
			ListViewItem[] array2 = array;
			foreach (ListViewItem item in array2)
			{
				TreeTableViewNode treeTableViewNode = Item2Node(item);
				if (treeTableViewNode != null)
				{
					treeTableViewNode.Selected = false;
				}
			}
		}
		finally
		{
			EndUpdate(adjustColumnWidths: false);
		}
	}

	private void DetectColumnWidthChanged()
	{
		for (int i = 0; i < _listView.Columns.Count; i++)
		{
			if (_listView.Columns[i].Width != ((i < _columnAttributes.Length) ? _columnAttributes[GetModelColumnIndex(i)].CachedWidth : (-1)))
			{
				if (IsTreeTableView() && i == 0 && _listView.Columns[i].Width < _minWidthOfNameColum)
				{
					_listView.Columns[i].Width = _minWidthOfNameColum;
				}
				else if (_listView.Columns[i].Width < _minWidthColum)
				{
					_listView.Columns[i].Width = _minWidthColum;
				}
				InvalidateCachedColumnInfo();
				OnColumnWidthChanged(EventArgs.Empty);
				break;
			}
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing)
		{
			Nodes.Clear();
			_nodes.Inserted -= OnNodesInserted;
			_nodes.Removed -= OnNodesRemoved;
			_nodes.Replaced -= OnNodesReplaced;
			_nodes.Cleared -= OnCleared;
			if (_model != null)
			{
				_model.ColumnsChanged -= OnModelColumnsChanged;
				_model.Inserted -= OnModelInserted;
				_model.Removed -= OnModelRemoved;
				_model.StructureChanged -= OnModelStructureChanged;
				_model.Changed -= OnModelChanged;
			}
			if (_toolTip != null)
			{
				_toolTip.Popup -= OnToolTip_Popup;
				_toolTip.Dispose();
			}
			if (components != null)
			{
				components.Dispose();
			}
			_listView.Clear();
			_listView.Dispose();
			_model = null;
		}
		base.Dispose(disposing);
	}

	public void DistributeColumnWidths()
	{
		try
		{
			BeginUpdate();
			if (ColumnsSortedByViewIndex.Count > 0)
			{
				int num = (base.Width - SystemInformation.VerticalScrollBarWidth - 2 * SystemInformation.Border3DSize.Width) / ColumnsSortedByViewIndex.Count;
				for (int i = 0; i < ColumnsSortedByViewIndex.Count; i++)
				{
					ColumnsSortedByViewIndex[i].Width = num;
				}
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	public void DistributeColumnWidths(params int[] modelColumnWeights)
	{
		if (Columns2.Count != modelColumnWeights.Length)
		{
			return;
		}
		try
		{
			BeginUpdate();
			int num = 0;
			for (int i = 0; i < modelColumnWeights.Length; i++)
			{
				num += modelColumnWeights[i];
			}
			if (num > 0)
			{
				int num2 = base.Width - SystemInformation.VerticalScrollBarWidth - 2 * SystemInformation.Border3DSize.Width;
				float num3 = num2 / num;
				int num4 = 0;
				for (int j = 0; j < Columns2.Count; j++)
				{
					int num5 = (int)(num3 * (float)modelColumnWeights[j]);
					Columns2[j].Width = num5;
					num4 += num5;
				}
				int num6 = 0;
				while (num4 < num2)
				{
					num6 %= Columns2.Count;
					Columns2[num6].Width++;
					num4++;
					num6++;
				}
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	public new DragDropEffects DoDragDrop(object data, DragDropEffects allowedEffects)
	{
		return _listView.DoDragDrop(data, allowedEffects);
	}

	private void DrawNode(Graphics g, TreeTableViewNode node, int nFlatIndex)
	{
		if (node != null)
		{
			DrawNodePlusMinusLines(g, node, nFlatIndex);
			DrawNodePlusMinus(g, node);
			DrawNodeCells(g, node);
		}
	}

	private void DrawNodeCells(Graphics g, TreeTableViewNode node)
	{
		Brush brush = ((!node.Selected) ? _backgroundBrush : (_listView.Focused ? s_activeSelectionBrush : s_inactiveSelectionBrush));
		for (int i = 0; i < Columns2.Count; i++)
		{
			ITreeTableViewRenderer columnRenderer = GetColumnRenderer(i);
			Rectangle bounds = node.GetBounds(i, CellBoundsPortion.CellLabel);
			g.FillRectangle(brush, bounds);
			if (i <= node.CellValues.Count)
			{
				columnRenderer.DrawCell(node, i, g);
			}
		}
	}

	private void DrawNodeFocus(Graphics g)
	{
		if (_focusedNode != null && _nFocusedModelColumnIndex >= 0)
		{
			Rectangle bounds = _focusedNode.GetBounds(_nFocusedModelColumnIndex, CellBoundsPortion.Editable);
			bounds.Width--;
			bounds.Height--;
			g.DrawRectangle(s_focusPen, bounds);
		}
	}

	private void DrawNodeGrid(Graphics g, TreeTableViewNode node, int nFlatIndex)
	{
		if (GridLines && Columns2.Count > 0)
		{
			for (int i = 0; i < Columns2.Count; i++)
			{
				Rectangle bounds = node.GetBounds(i, CellBoundsPortion.Cell);
				g.DrawLine(s_gridLinePen, bounds.Right - 1, bounds.Top, bounds.Right - 1, bounds.Bottom);
				g.DrawLine(s_gridLinePen, bounds.Left, bounds.Bottom, bounds.Right - 1, bounds.Bottom);
			}
		}
	}

	private void DrawNodePlusMinus(Graphics g, TreeTableViewNode node)
	{
		if (ShowPlusMinus && node.Nodes.Count > 0 && Columns2.Count > 0)
		{
			Image image = (node.Expanded ? s_minusImage : s_plusImage);
			Rectangle bounds = node.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.PlusMinus);
			Rectangle bounds2 = node.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.Cell);
			Rectangle rect = new Rectangle(bounds.Left + (bounds.Width - image.Width) / 2, bounds.Top + (bounds.Height - image.Height) / 2, image.Width, image.Height);
			if (bounds2.Contains(rect))
			{
				g.DrawImageUnscaled(image, rect);
			}
		}
	}

	private void DrawNodePlusMinusLines(Graphics g, TreeTableViewNode node, int nFlatIndex)
	{
		if (!ShowLines || !ShowPlusMinus || Columns2.Count <= 0)
		{
			return;
		}
		int level = node.Level;
		Rectangle bounds = node.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.PlusMinus);
		Rectangle bounds2 = node.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.Node);
		Point pt = new Point((bounds.Left + bounds.Right) / 2, bounds2.Top);
		Point pt2 = new Point(pt.X, bounds2.Bottom);
		if (!HasLevelBeforeNode(nFlatIndex, level))
		{
			pt.Y += bounds2.Height / 2 + 1;
		}
		if (!HasLevelAfterNode(nFlatIndex, level))
		{
			pt2.Y -= bounds2.Height / 2 + 1;
		}
		g.DrawLine(s_plusMinusLinePen, pt, pt2);
		pt = new Point((bounds.Left + bounds.Right) / 2, bounds2.Top + bounds2.Height / 2);
		g.DrawLine(pt2: new Point(bounds.Right + 1, pt.Y), pen: s_plusMinusLinePen, pt1: pt);
		pt = new Point((bounds.Left + bounds.Right) / 2, bounds2.Top);
		pt2 = new Point(pt.X, bounds2.Bottom);
		for (int num = level - 1; num >= 0; num--)
		{
			pt.X -= Indent;
			pt2.X -= Indent;
			if (HasLevelAfterNode(nFlatIndex, num))
			{
				g.DrawLine(s_plusMinusLinePen, pt, pt2);
			}
		}
	}

	internal void EndCollapse(TreeTableViewNode node)
	{
		if (node.Visible)
		{
			try
			{
				BeginUpdate();
				ListViewItem item = Node2Item(node);
				int level = node.Level;
				int num = _listView.ItemList.IndexOf(item);
				bool flag = false;
				int i = num + 1;
				int num2 = 0;
				for (; i < _listView.ItemList.Count; i++)
				{
					ListViewItem item2 = _listView.ItemList[i];
					TreeTableViewNode treeTableViewNode = Item2Node(item2);
					if (treeTableViewNode.Level <= level)
					{
						break;
					}
					if (treeTableViewNode.Selected)
					{
						flag = true;
					}
					num2++;
				}
				RemoveFlat(num + 1, num2);
				if (flag)
				{
					node.Selected = true;
					node.Focus(GetModelColumnIndex(0));
				}
				_hasLevelBeforeNodeCache.Clear();
				_hasLevelAfterNodeCache.Clear();
				Repaint(node);
			}
			finally
			{
				EndUpdate();
			}
		}
		if (_topNodeToPreserve != null && _topNodeToPreserve != TopNode)
		{
			TopNode = _topNodeToPreserve;
		}
		_topNodeToPreserve = null;
		TreeTableViewEventArgs e = new TreeTableViewEventArgs(node, TreeTableViewAction.Collapse);
		OnAfterCollapse(e);
		GetMinWidthOfNameColum();
	}

	internal bool EndEdit(bool bCancel)
	{
		return EndEdit(bCancel, bWillReopenImmediately: false);
	}

	private bool EndEdit(bool bCancel, bool bWillReopenImmediately)
	{
		if (_bInEndEdit)
		{
			return false;
		}
		try
		{
			_bInEndEdit = true;
			if (_listView.EditControl != null && _focusedNode != null && _nFocusedModelColumnIndex >= 0)
			{
				ITreeTableViewEditor columnEditor = GetColumnEditor(_nFocusedModelColumnIndex);
				if (!bCancel)
				{
					try
					{
						object value = columnEditor.AcceptEdit(_focusedNode, _listView.EditControl);
						TreeTableViewEditEventArgs treeTableViewEditEventArgs = new TreeTableViewEditEventArgs(_focusedNode, _nFocusedModelColumnIndex, value);
						OnAfterEdit(treeTableViewEditEventArgs);
						if (treeTableViewEditEventArgs.Cancel)
						{
							return false;
						}
						ITreeTableNode modelNode = GetModelNode(_focusedNode);
						if (modelNode != null)
						{
							modelNode.SetValue(_nFocusedModelColumnIndex, value);
						}
						else
						{
							_focusedNode.CellValues[_nFocusedModelColumnIndex] = value;
						}
						treeTableViewEditEventArgs = new TreeTableViewEditEventArgs(_focusedNode, _nFocusedModelColumnIndex, value);
						OnAfterEditAccepted(treeTableViewEditEventArgs);
					}
					catch (Exception ex)
					{
						_delayedEndEditorErrorHandler = new DelayedEndEditErrorHandler(this, columnEditor, ex);
						return false;
					}
				}
				else if (!bWillReopenImmediately)
				{
					TreeTableViewEditEventArgs treeTableViewEditEventArgs2 = new TreeTableViewEditEventArgs(_focusedNode, _nFocusedModelColumnIndex, null);
					OnAfterEditCancelled(treeTableViewEditEventArgs2);
					if (treeTableViewEditEventArgs2.Cancel)
					{
						return false;
					}
				}
			}
			_listView.CloseEditControl();
			return true;
		}
		finally
		{
			_bInEndEdit = false;
			InvokeListeningMethod("OnEndEdit");
		}
	}

	internal void EndExpand(TreeTableViewNode node)
	{
		if (node.Visible)
		{
			try
			{
				BeginUpdate();
				ListViewItem item = Node2Item(node);
				int num = _listView.ItemList.IndexOf(item);
				foreach (TreeTableViewNode node2 in node.Nodes)
				{
					InsertFlat(++num, node2);
				}
				foreach (TreeTableViewNode node3 in node.Nodes)
				{
					if (node3.Expanded)
					{
						EndExpand(node3);
					}
				}
				_hasLevelBeforeNodeCache.Clear();
				_hasLevelAfterNodeCache.Clear();
				Repaint(node);
			}
			finally
			{
				EndUpdate();
			}
		}
		if (_topNodeToPreserve != null && _topNodeToPreserve != TopNode)
		{
			TopNode = _topNodeToPreserve;
		}
		_topNodeToPreserve = null;
		TreeTableViewEventArgs e = new TreeTableViewEventArgs(node, TreeTableViewAction.Expand);
		OnAfterExpand(e);
		GetMinWidthOfNameColum();
	}

	private void GetMinWidthOfNameColum()
	{
		_minWidthOfNameColum = 50;
		int maxLevel = 0;
		GetMaxExpandLevel(Nodes, ref maxLevel);
		if (maxLevel > 0)
		{
			_minWidthOfNameColum += maxLevel * 20;
		}
	}

	private void GetMaxExpandLevel(TreeTableViewNodeCollection nodes, ref int maxLevel)
	{
		foreach (TreeTableViewNode node in nodes)
		{
			if (node.Visible)
			{
				if (node.Level > maxLevel)
				{
					maxLevel = node.Level;
				}
				if (node.Nodes.Count > 0)
				{
					GetMaxExpandLevel(node.Nodes, ref maxLevel);
				}
			}
		}
	}

	private bool IsTreeTableView()
	{
		if (Nodes.Count > 0)
		{
			foreach (TreeTableViewNode node in Nodes)
			{
				if (node.Nodes.Count > 0)
				{
					return true;
				}
			}
		}
		return false;
	}

	internal void EndSelect()
	{
		_iBeginSelect = Math.Max(0, _iBeginSelect - 1);
		if (_iBeginSelect != 0)
		{
			return;
		}
		if (_bSelectionChanged)
		{
			_bSelectionChanged = false;
			if (this.SelectionChanged != null)
			{
				this.SelectionChanged(this, EventArgs.Empty);
			}
		}
		if (_bFocusedColumnChanged)
		{
			_bFocusedColumnChanged = false;
			if (this.FocusedColumnChanged != null)
			{
				this.FocusedColumnChanged(this, EventArgs.Empty);
			}
		}
	}

	public void EndUpdate()
	{
		EndUpdate(adjustColumnWidths: true);
	}

	private void EndUpdate(bool adjustColumnWidths)
	{
		_nUpdateCount = Math.Max(0, _nUpdateCount - 1);
		if (_nUpdateCount == 0)
		{
			EndSelect();
			if (_bKeepColumnWidthsAdjusted && adjustColumnWidths)
			{
				AdjustColumnWidths();
			}
			Repaint();
			_listView.EndUpdate();
		}
	}

	public void ExpandAll()
	{
		try
		{
			BeginUpdate();
			IEnumerator enumerator = Nodes.GetEnumerator();
			while (enumerator.MoveNext())
			{
				((TreeTableViewNode)enumerator.Current).ExpandAll();
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	public void FitToControl(bool bWithHeader, bool bLastColumnOnly)
	{
		FitToControl(bWithHeader, bLastColumnOnly, bAll: false);
	}

	public void FitToControl(bool bWithHeader, bool bLastColumnOnly, bool bAll)
	{
		if (Columns2.Count <= 0)
		{
			return;
		}
		try
		{
			BeginUpdate();
			if (!bLastColumnOnly)
			{
				for (int i = 0; i < Columns2.Count; i++)
				{
					AdjustColumnWidth(i, bWithHeader);
				}
			}
			int num = base.Height - 2 * SystemInformation.Border3DSize.Height;
			int num2 = base.Width - 2 * SystemInformation.Border3DSize.Width;
			if (_nodes.Count > 0 && _nodes[_nodes.Count - 1].Bounds.Y + _nodes[_nodes.Count - 1].Bounds.Height > num)
			{
				num2 -= SystemInformation.VerticalScrollBarWidth;
			}
			int num3 = 0;
			for (int j = 0; j < ColumnsSortedByViewIndex.Count - 1; j++)
			{
				num3 += ColumnsSortedByViewIndex[j].Width;
			}
			if (num3 + ColumnsSortedByViewIndex[ColumnsSortedByViewIndex.Count - 1].Width < num2)
			{
				ColumnsSortedByViewIndex[ColumnsSortedByViewIndex.Count - 1].Width = num2 - num3;
			}
			else if (!bAll && ColumnsSortedByViewIndex.Count > 0)
			{
				int num4 = num2 / ColumnsSortedByViewIndex.Count;
				IEnumerator enumerator = ColumnsSortedByViewIndex.GetEnumerator();
				while (enumerator.MoveNext())
				{
					((ColumnHeader)enumerator.Current).Width = num4;
				}
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	internal void Focus(TreeTableViewNode node, int nModelColumnIndex)
	{
		Focus(node, nModelColumnIndex, bScroll: false);
	}

	internal void Focus(TreeTableViewNode node, int nModelColumnIndex, bool bScroll)
	{
		if (EndEdit(bCancel: false) && (node != _focusedNode || nModelColumnIndex != _nFocusedModelColumnIndex))
		{
			if (_focusedNode != null)
			{
				Repaint(_focusedNode);
			}
			_focusedNode = node;
			_nFocusedModelColumnIndex = nModelColumnIndex;
			if (_focusedNode != null && bScroll)
			{
				ScrollIntoView(_focusedNode, _nFocusedModelColumnIndex);
				Repaint(_focusedNode);
			}
			OnFocusedColumnChanged(EventArgs.Empty);
		}
	}

	internal Rectangle GetBounds(TreeTableViewNode node, int nModelColumnIndex, CellBoundsPortion portion)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem == null)
		{
			return Rectangle.Empty;
		}
		Rectangle bounds = _listView.GetBounds(listViewItem);
		switch (portion)
		{
		case CellBoundsPortion.Node:
			return bounds;
		case CellBoundsPortion.Cell:
		case CellBoundsPortion.CellLabel:
		{
			GetColumnBounds(nModelColumnIndex, out var num2, out var nWidth, out var fixedToRight);
			Rectangle result = new Rectangle(fixedToRight ? num2 : (bounds.Left + num2), bounds.Y, nWidth, bounds.Height);
			if (portion != CellBoundsPortion.Cell && GetViewColumnIndex(nModelColumnIndex) == 0)
			{
				int num3 = (ShowRootLines ? (node.Level + 1) : node.Level);
				return new Rectangle(result.X + num3 * Indent, result.Y, result.Width - num3 * Indent, result.Height);
			}
			return result;
		}
		case CellBoundsPortion.PlusMinus:
		{
			if (GetViewColumnIndex(nModelColumnIndex) != 0)
			{
				return Rectangle.Empty;
			}
			int num = (ShowRootLines ? node.Level : (node.Level - 1));
			Rectangle rectangle = new Rectangle(bounds.X + num * Indent, bounds.Y, Indent, bounds.Height);
			return new Rectangle(rectangle.X + (rectangle.Width - SystemInformation.SmallIconSize.Width) / 2, rectangle.Y + (rectangle.Height - SystemInformation.SmallIconSize.Height) / 2, SystemInformation.SmallIconSize.Width, SystemInformation.SmallIconSize.Height);
		}
		case CellBoundsPortion.Editable:
		{
			ITreeTableViewRenderer columnRenderer = GetColumnRenderer(nModelColumnIndex);
			using Graphics g = _listView.CreateGraphics();
			return columnRenderer.GetEditableArea(node, nModelColumnIndex, g);
		}
		default:
			throw new InvalidEnumArgumentException();
		}
	}

	private ColumnAttributes GetColumnAttributes(int nModelColumnIndex)
	{
		if (nModelColumnIndex < 0 || nModelColumnIndex >= Columns2.Count)
		{
			throw new ArgumentOutOfRangeException("nModelColumnIndex");
		}
		if (nModelColumnIndex >= _columnAttributes.Length)
		{
			ColumnAttributes[] array = new ColumnAttributes[nModelColumnIndex + 1];
			Array.Copy(_columnAttributes, array, _columnAttributes.Length);
			for (int i = _columnAttributes.Length; i < array.Length; i++)
			{
				array[i] = new ColumnAttributes();
			}
			_columnAttributes = array;
		}
		return _columnAttributes[nModelColumnIndex];
	}

	private void GetColumnBounds(int nModelColumnIndex, out int x, out int nWidth, out bool fixedToRight)
	{
		ColumnAttributes columnAttributes = _columnAttributes[nModelColumnIndex];
		if (columnAttributes.CachedX < 0)
		{
			if (GetViewColumnIndex(nModelColumnIndex) == 0)
			{
				columnAttributes.CachedX = 0;
			}
			else
			{
				GetColumnBounds(GetModelColumnIndex(GetViewColumnIndex(nModelColumnIndex) - 1), out var num, out var nWidth2, out var _);
				columnAttributes.CachedX = num + nWidth2;
			}
		}
		if (columnAttributes.CachedWidth < 0)
		{
			columnAttributes.CachedWidth = Columns2[nModelColumnIndex].Width;
		}
		x = columnAttributes.CachedX;
		nWidth = columnAttributes.CachedWidth;
		fixedToRight = false;
		if (LastColumnFixedToRight && GetViewColumnIndex(nModelColumnIndex) == _columnAttributes.Length - 1)
		{
			int num2 = base.Width - SystemInformation.VerticalScrollBarWidth - SystemInformation.Border3DSize.Width - columnAttributes.CachedWidth;
			if (num2 < columnAttributes.CachedX)
			{
				x = num2;
				fixedToRight = true;
			}
		}
	}

	public ITreeTableViewEditor GetColumnEditor(int nModelColumnIndex)
	{
		return GetColumnAttributes(nModelColumnIndex).Editor;
	}

	public ITreeTableViewRenderer GetColumnRenderer(int nModelColumnIndex)
	{
		return GetColumnAttributes(nModelColumnIndex).Renderer;
	}

	public long GetEditPositionOffset(TreeTableViewNode viewNode, int nIndex)
	{
		if (viewNode != null && _listView.EditControl != null && _focusedNode != null && _nFocusedModelColumnIndex >= 0 && GetColumnEditor(_nFocusedModelColumnIndex) is ITreeTableViewEditor2 treeTableViewEditor)
		{
			return treeTableViewEditor.GetPositionOffset(_listView.EditControl);
		}
		return 0L;
	}

	public TreeTableViewNode GetFocusedNode(out int nModelColumnIndex)
	{
		nModelColumnIndex = _nFocusedModelColumnIndex;
		return _focusedNode;
	}

	private int GetLastFlatChildIndex(TreeTableViewNode node)
	{
		int level = node.Level;
		for (int i = _listView.ItemList.IndexOf(Node2Item(node)) + 1; i < _listView.ItemList.Count; i++)
		{
			if (Item2Node(_listView.ItemList[i]).Level <= level)
			{
				return i - 1;
			}
		}
		return _listView.ItemList.Count - 1;
	}

	public int GetModelColumnIndex(int viewColumnIndex)
	{
		return _columnIndexMapper.GetModelIndex(viewColumnIndex);
	}

	public ITreeTableNode GetModelNode(TreeTableViewNode viewNode)
	{
		if (viewNode == null)
		{
			return null;
		}
		_nodeToModel.TryGetValue(viewNode, out var value);
		return value;
	}

	internal TreeTableViewNode GetNextVisibleNode(TreeTableViewNode node)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem != null)
		{
			int num = _listView.ItemList.IndexOf(listViewItem);
			if (num + 1 < _listView.ItemList.Count)
			{
				ListViewItem item = _listView.ItemList[num + 1];
				return Item2Node(item);
			}
		}
		return null;
	}

	public TreeTableViewNode GetNodeAt(int x, int y)
	{
		int nModelColumnIndex;
		return GetNodeAt(x, y, out nModelColumnIndex);
	}

	public TreeTableViewNode GetNodeAt(int x, int y, out int nModelColumnIndex)
	{
		LVHITTESTINFO lVHITTESTINFO = default(LVHITTESTINFO);
		lVHITTESTINFO.pt = default(POINT);
		LVHITTESTINFO hitTestInfo = lVHITTESTINFO;
		hitTestInfo.pt.x = x;
		hitTestInfo.pt.y = y;
		User32.SendMessage(_listView.Handle, 4153, 0u, ref hitTestInfo);
		if (hitTestInfo.iItem >= 0 && hitTestInfo.iSubItem >= 0)
		{
			TreeTableViewNode treeTableViewNode = Item2Node(_listView.ItemList[hitTestInfo.iItem]);
			if (LastColumnFixedToRight && GetBounds(treeTableViewNode, Columns.Count - 1, CellBoundsPortion.Cell).Contains(x, y))
			{
				hitTestInfo.iSubItem = Columns.Count - 1;
			}
			nModelColumnIndex = GetModelColumnIndex(hitTestInfo.iSubItem);
			return treeTableViewNode;
		}
		nModelColumnIndex = -1;
		return null;
	}

	public TreeTableViewNode GetNodeAtRow(int nRow)
	{
		return Item2Node(_listView.ItemList[nRow]);
	}

	public int GetNodeCount(bool bIncludeSubTrees)
	{
		int num = Nodes.Count;
		if (bIncludeSubTrees)
		{
			foreach (TreeTableViewNode node in Nodes)
			{
				num += node.GetNodeCount(bIncludeSubtrees: true);
			}
		}
		return num;
	}

	internal TreeTableViewNode GetPrevVisibleNode(TreeTableViewNode node)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem != null)
		{
			int num = _listView.ItemList.IndexOf(listViewItem);
			if (num - 1 >= 0)
			{
				ListViewItem item = _listView.ItemList[num - 1];
				return Item2Node(item);
			}
		}
		return null;
	}

	public int GetRowOfNode(TreeTableViewNode node)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem == null)
		{
			return -1;
		}
		return _listView.ItemList.IndexOf(listViewItem);
	}

	public int GetViewColumnIndex(int modelColumnIndex)
	{
		return _columnIndexMapper.GetViewIndex(modelColumnIndex);
	}

	public int[] GetViewColumnIndices()
	{
		if (!AllowColumnReorder)
		{
			throw new InvalidOperationException("This method must not be called if AllowColumnReorder is set to false.");
		}
		int[] array = new int[Columns2.Count];
		for (int i = 0; i < array.Length; i++)
		{
			array[i] = _columnIndexMapper.GetViewIndex(i);
		}
		return array;
	}

	public TreeTableViewNode GetViewNode(ITreeTableNode modelNode)
	{
		return GetViewNode(modelNode, null);
	}

	public TreeTableViewNode GetViewNode(ITreeTableNode modelNode, TreeTableModelEventArgs e)
	{
		TreeTableViewNode value = null;
		if (modelNode != null)
		{
			_modelToNode.TryGetValue(modelNode, out value);
		}
		if (value == null && modelNode != null && modelNode.Parent != null && (e == null || !e.DontCreateViewNode))
		{
			TreeTableViewNode viewNode = GetViewNode(modelNode.Parent);
			if (viewNode != null)
			{
				BeginExpand(viewNode, bTriggerEvent: false);
			}
			value = null;
			if (modelNode != null)
			{
				_modelToNode.TryGetValue(modelNode, out value);
			}
		}
		return value;
	}

	private void HandleClick(object sender, EventArgs e)
	{
		OnClick(e);
	}

	private void HandleColumnClick(object sender, ColumnClickEventArgs e)
	{
		ColumnClickEventArgs e2 = new ColumnClickEventArgs(GetModelColumnIndex(e.Column));
		OnColumnClick(e2);
	}

	private void HandleColumnRClick(object sender, MouseEventArgs e)
	{
		OnColumnRClick(e);
	}

	private void HandleColumnReordered()
	{
		int[] array = new int[_listView.Columns.Count];
		for (int i = 0; i < _listView.Columns.Count; i++)
		{
			int num = (int)_listView.Columns[i].Tag;
			array[num] = i;
		}
		SetViewColumnIndices(array);
	}

	private void HandleColumnWidthChanging(object sender, ColumnWidthChangingEventArgs e)
	{
		ColumnWidthChangingEventArgs columnWidthChangingEventArgs = new ColumnWidthChangingEventArgs(GetModelColumnIndex(e.ColumnIndex), e.NewWidth, e.Cancel);
		OnColumnWidthChanging(columnWidthChangingEventArgs);
		e.Cancel = columnWidthChangingEventArgs.Cancel;
	}

	private void HandleDoubleClick(object sender, EventArgs e)
	{
		OnDoubleClick(e);
	}

	private void HandleDragDrop(object sender, DragEventArgs e)
	{
		_nDelayBeginEdit = -1L;
		_rectDelayBeginEdit = Rectangle.Empty;
		OnDragDrop(e);
	}

	private void HandleDragEnter(object sender, DragEventArgs e)
	{
		_nDelayBeginEdit = -1L;
		_rectDelayBeginEdit = Rectangle.Empty;
		OnDragEnter(e);
	}

	private void HandleDragLeave(object sender, EventArgs e)
	{
		_nDelayBeginEdit = -1L;
		_rectDelayBeginEdit = Rectangle.Empty;
		OnDragLeave(e);
	}

	private void HandleDragOver(object sender, DragEventArgs e)
	{
		_nDelayBeginEdit = -1L;
		_rectDelayBeginEdit = Rectangle.Empty;
		Point pt = PointToClient(new Point(e.X, e.Y));
		TreeTableViewNode nodeAt = GetNodeAt(pt.X, pt.Y);
		if (nodeAt != null && nodeAt.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.PlusMinus).Contains(pt) && !nodeAt.Expanded)
		{
			nodeAt.Expand();
		}
		if (DateTime.Now.Ticks - _nDelayAutoScroll > 1000000)
		{
			_nDelayAutoScroll = DateTime.Now.Ticks;
			ListViewItem listViewItem = Node2Item(nodeAt);
			if (listViewItem != null)
			{
				int num = _listView.ItemList.IndexOf(listViewItem);
				if (num > 0)
				{
					_listView.ItemList[num - 1].EnsureVisible();
				}
				if (num < _listView.ItemList.Count - 1)
				{
					_listView.ItemList[num + 1].EnsureVisible();
				}
			}
		}
		OnDragOver(e);
	}

	private void HandleEditControlLostFocus()
	{
		EndEdit(bCancel: false);
	}

	private void HandleEnter(object sender, EventArgs e)
	{
		OnEnter(e);
	}

	private void HandleGiveFeedback(object sender, GiveFeedbackEventArgs e)
	{
		OnGiveFeedback(e);
	}

	private void HandleGotFocus(object sender, EventArgs e)
	{
		OnGotFocus(e);
	}

	private void HandleHelpRequested(object sender, HelpEventArgs e)
	{
		OnHelpRequested(e);
	}

	private void HandleItemActivate(object sender, EventArgs e)
	{
		OnNodeActivate(e);
	}

	private void HandleItemDrag(object sender, ItemDragEventArgs e)
	{
		TreeTableViewNode treeTableViewNode = Item2Node(e.Item as ListViewItem);
		if (treeTableViewNode != null)
		{
			TreeTableViewDragEventArgs e2 = new TreeTableViewDragEventArgs(treeTableViewNode, e.Button);
			OnNodeDrag(e2);
		}
	}

	private void HandleKeyDown(object sender, KeyEventArgs e)
	{
		OnKeyDown(e);
	}

	private void HandleKeyPress(object sender, KeyPressEventArgs e)
	{
		OnKeyPress(e);
	}

	private void HandleKeyUp(object sender, KeyEventArgs e)
	{
		OnKeyUp(e);
	}

	private void HandleLeave(object sender, EventArgs e)
	{
		OnLeave(e);
	}

	private void HandleLostFocus(object sender, EventArgs e)
	{
		OnLostFocus(e);
		if (!_toolTipRectangle.IsEmpty)
		{
			if (_toolTip != null)
			{
				_toolTip.Hide(_listView);
			}
			_toolTipRectangle = Rectangle.Empty;
		}
	}

	private void HandleMouseDown(object sender, MouseEventArgs e)
	{
		OnMouseDown(e);
	}

	private void HandleMouseEnter(object sender, EventArgs e)
	{
		OnMouseEnter(e);
	}

	private void HandleMouseHover()
	{
		bool flag = false;
		try
		{
			using Graphics g = CreateGraphics();
			Point pt = PointToClient(Control.MousePosition);
			if (!_toolTipRectangle.IsEmpty && _toolTipRectangle.Contains(pt))
			{
				return;
			}
			int nModelColumnIndex;
			TreeTableViewNode nodeAt = GetNodeAt(pt.X, pt.Y, out nModelColumnIndex);
			if (nodeAt == null || nModelColumnIndex < 0)
			{
				return;
			}
			ColumnAttributes columnAttributes = GetColumnAttributes(nModelColumnIndex);
			if (columnAttributes == null || columnAttributes.Renderer == null)
			{
				return;
			}
			if (GetModelNode(nodeAt) is ITreeTableNode2 treeTableNode && !string.IsNullOrEmpty(treeTableNode.GetToolTipText(nModelColumnIndex)))
			{
				string toolTipText = treeTableNode.GetToolTipText(nModelColumnIndex);
				flag = true;
				_toolTipRectangle = GetBounds(nodeAt, nModelColumnIndex, CellBoundsPortion.Editable);
				_toolTip.Show(toolTipText, _listView, pt.X, pt.Y + 24);
				return;
			}
			bool flag2 = false;
			if (columnAttributes.Renderer is ITreeTableViewRenderer2)
			{
				flag2 = ((ITreeTableViewRenderer2)columnAttributes.Renderer).NeedsTooltip(nodeAt, nModelColumnIndex);
			}
			int preferredWidth = columnAttributes.Renderer.GetPreferredWidth(nodeAt, nModelColumnIndex, g);
			Rectangle bounds = GetBounds(nodeAt, nModelColumnIndex, CellBoundsPortion.CellLabel);
			if (flag2 || preferredWidth > bounds.Width || bounds.Left + preferredWidth > base.Width - SystemInformation.VerticalScrollBarWidth)
			{
				string stringRepresentation = columnAttributes.Renderer.GetStringRepresentation(nodeAt, nModelColumnIndex);
				flag = true;
				_toolTipRectangle = GetBounds(nodeAt, nModelColumnIndex, CellBoundsPortion.Editable);
				_toolTip.Show(stringRepresentation, _listView, pt.X, pt.Y + 24);
			}
		}
		catch
		{
		}
		finally
		{
			if (!flag)
			{
				_toolTip.Hide(_listView);
				_toolTipRectangle = Rectangle.Empty;
			}
		}
	}

	private void HandleMouseHover(object sender, EventArgs e)
	{
		OnMouseHover(e);
	}

	private void HandleMouseLeave(object sender, EventArgs e)
	{
		OnMouseLeave(e);
		if (!RectangleToScreen(base.Bounds).Contains(Control.MousePosition))
		{
			_toolTip.Hide(_listView);
			_toolTipRectangle = Rectangle.Empty;
			_currentMousePosition = Point.Empty;
			_bWindowInFront = false;
		}
	}

	private void HandleMouseMove(object sender, MouseEventArgs e)
	{
		OnMouseMove(e);
		if (!_toolTipRectangle.IsEmpty && !_toolTipRectangle.Contains(e.X, e.Y))
		{
			_toolTip.Hide(_listView);
			_toolTipRectangle = Rectangle.Empty;
		}
		_currentMousePosition = new Point(e.X, e.Y);
		_bWindowInFront = true;
	}

	private void HandleMouseUp(object sender, MouseEventArgs e)
	{
		OnMouseUp(e);
	}

	private void HandleMouseWheel(object sender, MouseEventArgs e)
	{
		OnMouseWheel(e);
	}

	private void HandlePaint(PaintEventArgs e)
	{
		DetectColumnWidthChanged();
		if (_listView.TopItem == null)
		{
			return;
		}
		e.Graphics.FillRectangle(_backgroundBrush, e.ClipRectangle);
		int num = _listView.GetBounds(_listView.TopItem).Height;
		int num2 = _listView.ItemList.IndexOf(_listView.TopItem);
		int num3 = ((num != 0) ? (num2 + base.Height / num + 1) : num2);
		if (_bGridLines)
		{
			num2--;
			num3++;
		}
		num2 = Math.Max(num2, 0);
		num3 = Math.Min(num3, _listView.ItemList.Count - 1);
		for (int i = num2; i <= num3; i++)
		{
			TreeTableViewNode node = Item2Node(_listView.ItemList[i]);
			DrawNode(e.Graphics, node, i);
		}
		bool flag = false;
		for (int j = num2; j <= num3; j++)
		{
			TreeTableViewNode treeTableViewNode = Item2Node(_listView.ItemList[j]);
			DrawNodeGrid(e.Graphics, treeTableViewNode, j);
			if (treeTableViewNode == _focusedNode)
			{
				flag = true;
			}
		}
		if (flag)
		{
			DrawNodeFocus(e.Graphics);
		}
		OnPaint(e);
	}

	private void HandleQueryContinueDrag(object sender, QueryContinueDragEventArgs e)
	{
		OnQueryContinueDrag(e);
		_listView.Refresh();
	}

	private void HandleSelectedIndexChanged(object sender, EventArgs e)
	{
		if (_listView.EditControl == null)
		{
			if ((_focusedNode == null || _focusedNode.Item == null) && Columns2.Count > 0 && _listView.SelectedItemList.Count > 0)
			{
				_focusedNode = Item2Node(_listView.SelectedItemList[0]);
				_listView.SelectedItemList[0].Focused = true;
				if (_nFocusedModelColumnIndex < 0)
				{
					_nFocusedModelColumnIndex = 0;
				}
			}
			else if (_focusedNode != null && _listView.SelectedItemList.Count == 0)
			{
				_focusedNode = null;
			}
			Repaint();
		}
		OnSelectionChanged(e);
	}

	private bool HasLevelAfterNode(int nFlatIndex, int nLevel)
	{
		Point key = new Point(nLevel, nFlatIndex);
		if (!_hasLevelAfterNodeCache.TryGetValue(key, out var value))
		{
			value = false;
			int num = _listView.ItemList.Count - 1;
			for (int i = nFlatIndex + 1; i < _listView.ItemList.Count; i++)
			{
				int level = Item2Node(_listView.ItemList[i]).Level;
				if (level == nLevel)
				{
					value = true;
					num = i;
					break;
				}
				if (level < nLevel)
				{
					num = i;
					break;
				}
			}
			for (int j = nFlatIndex + 1; j < num; j++)
			{
				_hasLevelAfterNodeCache[new Point(nLevel, j)] = value;
			}
		}
		return value;
	}

	private bool HasLevelBeforeNode(int nFlatIndex, int nLevel)
	{
		Point key = new Point(nLevel, nFlatIndex);
		if (!_hasLevelBeforeNodeCache.TryGetValue(key, out var value))
		{
			value = false;
			int num = 0;
			for (int num2 = nFlatIndex - 1; num2 >= 0; num2--)
			{
				if (Item2Node(_listView.ItemList[num2]).Level <= nLevel)
				{
					value = true;
					num = num2;
					break;
				}
			}
			for (int num3 = nFlatIndex - 1; num3 > num; num3--)
			{
				_hasLevelBeforeNodeCache[new Point(nLevel, num3)] = value;
			}
		}
		return value;
	}

	private bool HookChar(char c)
	{
		if (_bImmediateEdit && _focusedNode != null && _nFocusedModelColumnIndex >= 0 && _listView.EditControl == null)
		{
			bool flag = char.IsLetterOrDigit(c) || char.IsPunctuation(c) || char.IsSeparator(c) || char.IsSymbol(c);
			if (c == ' ')
			{
				flag = false;
			}
			if (flag && BeginEdit(_focusedNode, _nFocusedModelColumnIndex, c, 0L))
			{
				return true;
			}
		}
		return false;
	}

	private void HookColumnHeaderDoubleClick(int nModelColumnIndex)
	{
		AdjustColumnWidth(nModelColumnIndex, bConsiderHeaderText: true);
		ColumnClickEventArgs e = new ColumnClickEventArgs(nModelColumnIndex);
		OnColumnDblClick(e);
	}

	private void HookColumnHeaderEndDrag(int viewColumnIndex)
	{
		int num = 0;
		int num2 = -1;
		for (int i = 0; i < _listView.Columns.Count; i++)
		{
			int num3 = num + _listView.Columns[i].Width;
			int num4 = PointToClient(Control.MousePosition).X;
			if (num <= num4 && num4 <= (num + num3) / 2)
			{
				num2 = i;
				break;
			}
			if ((num + num3) / 2 <= num4 && num4 <= num3)
			{
				num2 = i + 1;
				break;
			}
			num = num3;
		}
		if (num2 >= 0 && viewColumnIndex != num2)
		{
			_delayedMoveColumnHandler = new DelayedMoveColumnHandler(this, viewColumnIndex, num2);
		}
	}

	private bool HookEscape()
	{
		if (_focusedNode != null && _nFocusedModelColumnIndex >= 0 && _focusedNode.IsEditing(_nFocusedModelColumnIndex) && !_bInEndEdit)
		{
			EndEdit(bCancel: true);
			return true;
		}
		return false;
	}

	private bool HookKeyDown(Keys keys)
	{
		switch (keys)
		{
		case Keys.Space:
			if (_focusedNode == null || _nFocusedModelColumnIndex < 0 || !BeginEdit(_focusedNode, _nFocusedModelColumnIndex))
			{
				return false;
			}
			return true;
		case Keys.Prior:
			if (_focusedNode != null)
			{
				TreeTableViewNode treeTableViewNode4 = Item2Node(FirstItemInView);
				if (treeTableViewNode4 == _focusedNode)
				{
					ListViewItem firstItemInView2 = FirstItemInView;
					ListViewItem lastItemInView2 = LastItemInView;
					if (firstItemInView2 != null && lastItemInView2 != null)
					{
						int num3 = (lastItemInView2.Index - firstItemInView2.Index + 1) * firstItemInView2.Bounds.Height;
						User32.SendMessage(_listView.Handle, 4116, 0u, (uint)(-num3));
						_bQueueScroll = true;
					}
					treeTableViewNode4 = Item2Node(FirstItemInView);
				}
				if (treeTableViewNode4 != null)
				{
					if (_nFocusedModelColumnIndex >= 0)
					{
						Focus(treeTableViewNode4, _nFocusedModelColumnIndex);
					}
					else if (Columns2.Count > 0)
					{
						Focus(treeTableViewNode4, GetModelColumnIndex(0));
					}
				}
			}
			return false;
		case Keys.Next:
			if (_focusedNode != null)
			{
				TreeTableViewNode treeTableViewNode = Item2Node(LastItemInView);
				if (treeTableViewNode == _focusedNode)
				{
					ListViewItem firstItemInView = FirstItemInView;
					ListViewItem lastItemInView = LastItemInView;
					if (firstItemInView != null && lastItemInView != null)
					{
						int lParam = (lastItemInView.Index - firstItemInView.Index + 1) * firstItemInView.Bounds.Height;
						User32.SendMessage(_listView.Handle, 4116, 0u, (uint)lParam);
						_bQueueScroll = true;
					}
					treeTableViewNode = Item2Node(LastItemInView);
				}
				if (treeTableViewNode != null)
				{
					if (_nFocusedModelColumnIndex >= 0)
					{
						Focus(treeTableViewNode, _nFocusedModelColumnIndex);
					}
					else if (Columns2.Count > 0)
					{
						Focus(treeTableViewNode, GetModelColumnIndex(0));
					}
				}
			}
			return false;
		case Keys.End:
			if (_listView.ItemList.Count > 0)
			{
				TreeTableViewNode treeTableViewNode2 = Item2Node(_listView.ItemList[_listView.ItemList.Count - 1]);
				if (treeTableViewNode2 != null)
				{
					if (_nFocusedModelColumnIndex < 0)
					{
						if (Columns2.Count > 0)
						{
							Focus(treeTableViewNode2, GetModelColumnIndex(0));
						}
					}
					else
					{
						Focus(treeTableViewNode2, _nFocusedModelColumnIndex);
					}
				}
			}
			return false;
		case Keys.Home:
			if (_listView.ItemList.Count > 0)
			{
				TreeTableViewNode treeTableViewNode3 = Item2Node(_listView.ItemList[0]);
				if (treeTableViewNode3 != null)
				{
					if (_nFocusedModelColumnIndex < 0)
					{
						if (Columns2.Count > 0)
						{
							Focus(treeTableViewNode3, GetModelColumnIndex(0));
						}
					}
					else
					{
						Focus(treeTableViewNode3, _nFocusedModelColumnIndex);
					}
				}
			}
			return false;
		case Keys.Left:
			if (_focusedNode != null)
			{
				int num2 = GetViewColumnIndex(_nFocusedModelColumnIndex) - 1;
				if (num2 < 0)
				{
					if (_focusedNode.Expanded)
					{
						_focusedNode.Collapse();
					}
				}
				else
				{
					Focus(_focusedNode, GetModelColumnIndex(num2));
				}
			}
			return true;
		case Keys.Up:
			if (_focusedNode != null)
			{
				TreeTableViewNode prevVisibleNode = _focusedNode.PrevVisibleNode;
				if (prevVisibleNode != null)
				{
					if (_nFocusedModelColumnIndex < 0)
					{
						if (Columns2.Count > 0)
						{
							Focus(prevVisibleNode, GetModelColumnIndex(0));
						}
					}
					else
					{
						Focus(prevVisibleNode, _nFocusedModelColumnIndex);
					}
				}
			}
			return false;
		case Keys.Right:
			if (_focusedNode != null && _nFocusedModelColumnIndex >= 0)
			{
				int num = GetViewColumnIndex(_nFocusedModelColumnIndex) + 1;
				if (num >= Columns2.Count)
				{
					if (!_focusedNode.Expanded)
					{
						_focusedNode.Expand();
					}
				}
				else
				{
					Focus(_focusedNode, GetModelColumnIndex(num));
				}
			}
			return true;
		case Keys.Down:
			if (_focusedNode != null)
			{
				TreeTableViewNode nextVisibleNode = _focusedNode.NextVisibleNode;
				if (nextVisibleNode != null)
				{
					if (_nFocusedModelColumnIndex < 0)
					{
						if (Columns2.Count > 0)
						{
							Focus(nextVisibleNode, GetModelColumnIndex(0));
						}
					}
					else
					{
						Focus(nextVisibleNode, _nFocusedModelColumnIndex);
					}
				}
			}
			return false;
		case Keys.Multiply:
		{
			DateTime stopAfter = DateTime.Now + new TimeSpan(0, 0, 5);
			try
			{
				BeginUpdate();
				Cursor = System.Windows.Forms.Cursors.WaitCursor;
				IEnumerator enumerator = SelectedNodes.GetEnumerator();
				while (enumerator.MoveNext())
				{
					((TreeTableViewNode)enumerator.Current).ExpandAll(stopAfter);
				}
				return false;
			}
			finally
			{
				Cursor = System.Windows.Forms.Cursors.Default;
				EndUpdate();
			}
		}
		case Keys.Add:
			foreach (TreeTableViewNode selectedNode in SelectedNodes)
			{
				selectedNode.Expand();
			}
			return false;
		case Keys.Subtract:
			foreach (TreeTableViewNode selectedNode2 in SelectedNodes)
			{
				selectedNode2.Collapse();
			}
			return false;
		case Keys.Divide:
			try
			{
				BeginUpdate();
				Cursor = System.Windows.Forms.Cursors.WaitCursor;
				IEnumerator enumerator = SelectedNodes.GetEnumerator();
				while (enumerator.MoveNext())
				{
					((TreeTableViewNode)enumerator.Current).CollapseAll();
				}
			}
			finally
			{
				Cursor = System.Windows.Forms.Cursors.Default;
				EndUpdate();
			}
			return false;
		default:
			return false;
		}
	}

	private bool HookLButtonDblClk(Point point)
	{
		if (_bOpenEditOnDblClk)
		{
			int nModelColumnIndex;
			TreeTableViewNode nodeAt = GetNodeAt(point.X, point.Y, out nModelColumnIndex);
			if (nodeAt != null && nModelColumnIndex >= 0 && nodeAt.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel).Contains(point.X, point.Y))
			{
				nodeAt.Focus(nModelColumnIndex);
				if (BeginEdit(_focusedNode, _nFocusedModelColumnIndex))
				{
					_nDelayBeginEdit = -1L;
					_rectDelayBeginEdit = Rectangle.Empty;
					return true;
				}
			}
		}
		_nDelayBeginEdit = -1L;
		_rectDelayBeginEdit = Rectangle.Empty;
		if (_toggleOnDblClk)
		{
			GetNodeAt(point.X, point.Y, out var _)?.Toggle();
		}
		return false;
	}

	private bool HookLButtonDown(Point point)
	{
		int nModelColumnIndex;
		TreeTableViewNode nodeAt = GetNodeAt(point.X, point.Y, out nModelColumnIndex);
		if (nodeAt != null)
		{
			if (nodeAt.GetBounds(GetModelColumnIndex(0), CellBoundsPortion.PlusMinus).Contains(point.X, point.Y) && EndEdit(bCancel: false))
			{
				nodeAt.Toggle();
				return false;
			}
			Rectangle bounds = nodeAt.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
			Rectangle bounds2 = nodeAt.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable);
			if (bounds.Contains(point.X, point.Y))
			{
				ITreeTableViewEditor columnEditor = GetColumnEditor(nModelColumnIndex);
				if (columnEditor.OneClickEdit(nodeAt, nModelColumnIndex))
				{
					DeselectAll();
					nodeAt.Selected = true;
					nodeAt.Focus(nModelColumnIndex);
				}
				if (nodeAt == GetFocusedNode(out var nModelColumnIndex2) && nModelColumnIndex == nModelColumnIndex2 && bounds2.Contains(point.X, point.Y) && base.ContainsFocus)
				{
					if (nodeAt != null && nodeAt.View != null && columnEditor.OneClickEdit(nodeAt, nModelColumnIndex))
					{
						return BeginEdit(nodeAt, nModelColumnIndex);
					}
					_nDelayBeginEdit = DateTime.Now.Ticks;
					Size dragSize = SystemInformation.DragSize;
					_rectDelayBeginEdit = new Rectangle(point.X - dragSize.Width / 2, point.Y - dragSize.Height / 2, dragSize.Width, dragSize.Height);
					return false;
				}
				if (!EndEdit(bCancel: false))
				{
					return true;
				}
				if (!MultiSelect)
				{
					DeselectAll();
					nodeAt.Selected = true;
				}
				nodeAt.Focus(nModelColumnIndex, bScroll: false);
			}
		}
		else if (!EndEdit(bCancel: false))
		{
			return true;
		}
		return false;
	}

	private bool HookMouseWheel()
	{
		_bQueueScroll = true;
		return false;
	}

	private bool HookRButtonDown(Point point)
	{
		int nModelColumnIndex;
		TreeTableViewNode nodeAt = GetNodeAt(point.X, point.Y, out nModelColumnIndex);
		if (nodeAt != null && nodeAt.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel).Contains(point.X, point.Y))
		{
			nodeAt.Focus(nModelColumnIndex, bScroll: false);
		}
		return false;
	}

	private bool HookReturn()
	{
		if (_focusedNode != null && _nFocusedModelColumnIndex >= 0 && _focusedNode.IsEditing(_nFocusedModelColumnIndex) && !_bInEndEdit)
		{
			EndEdit(bCancel: false);
			return true;
		}
		return false;
	}

	private bool HookScroll()
	{
		OnScroll(EventArgs.Empty);
		return !EndEdit(bCancel: false);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		base.SuspendLayout();
		base.Name = "TreeTableView";
		base.ResumeLayout(false);
		this._toolTip.Popup += new System.Windows.Forms.PopupEventHandler(OnToolTip_Popup);
	}

	private void OnToolTip_Popup(object sender, PopupEventArgs e)
	{
		try
		{
			int num = Screen.PrimaryScreen.WorkingArea.Width;
			int num2 = Screen.PrimaryScreen.WorkingArea.Height;
			if (e.ToolTipSize.Width > num)
			{
				e.ToolTipSize = new Size(num - 1, e.ToolTipSize.Height);
			}
			if (e.ToolTipSize.Height > num2)
			{
				e.ToolTipSize = new Size(e.ToolTipSize.Width, num2 - 1);
			}
		}
		catch (Exception ex)
		{
			Log.Error("InoControls.TreeTableView.OnToolTip_Popup ::" + ex.Message);
		}
	}

	internal void InsertFlat(int nIndex, TreeTableViewNode node)
	{
		ListViewItem item = (node.Item = new ListViewItem
		{
			Tag = node
		});
		_listView.ItemList.Insert(nIndex, item);
		UpdateIncrementalSearchStrings(node);
		if (_bKeepColumnWidthsAdjusted)
		{
			AdjustColumnWidths();
		}
	}

	internal void InsertFlat(int nIndex, IEnumerable<TreeTableViewNode> nodes)
	{
		LList<ListViewItem> lList = new LList<ListViewItem>();
		foreach (TreeTableViewNode node in nodes)
		{
			ListViewItem item = (node.Item = new ListViewItem
			{
				Tag = node
			});
			lList.Add(item);
			UpdateIncrementalSearchStrings(node);
		}
		_listView.ItemList.InsertRange(nIndex, lList);
		if (_bKeepColumnWidthsAdjusted)
		{
			AdjustColumnWidths();
		}
	}

	private void InsertModelNode(ITreeTableNode parentModelNode, int nChildIndex, ITreeTableNode childModelNode)
	{
		TreeTableViewNode viewNode = GetViewNode(parentModelNode);
		if ((parentModelNode == null || viewNode != null) && (viewNode == null || viewNode.Nodes.Count != 1 || !viewNode.Nodes[0].CellValues.Placeholder))
		{
			_ = Model.ColumnCount;
			TreeTableViewNode treeTableViewNode = new TreeTableViewNode();
			treeTableViewNode.Collapse();
			_nodeToModel[treeTableViewNode] = childModelNode;
			_modelToNode[childModelNode] = treeTableViewNode;
			UpdateModelNode(childModelNode, null);
			if (viewNode != null)
			{
				viewNode.Nodes.Insert(nChildIndex, treeTableViewNode);
			}
			else
			{
				Nodes.Insert(nChildIndex, treeTableViewNode);
			}
			if (childModelNode.HasChildren)
			{
				TreeTableViewNode treeTableViewNode2 = new TreeTableViewNode();
				treeTableViewNode2.CellValues.Placeholder = true;
				TreeTableViewNode node = treeTableViewNode2;
				treeTableViewNode.Nodes.Add(node);
			}
		}
	}

	private void InsertModelNodes(ITreeTableNode parentModelNode, int nChildIndex, IEnumerable<ITreeTableNode> childModelNodes)
	{
		TreeTableViewNode viewNode = GetViewNode(parentModelNode);
		if ((parentModelNode != null && viewNode == null) || (viewNode != null && viewNode.Nodes.Count == 1 && viewNode.Nodes[0].CellValues.Placeholder))
		{
			return;
		}
		_ = Model.ColumnCount;
		LList<TreeTableViewNode> lList = new LList<TreeTableViewNode>();
		foreach (ITreeTableNode childModelNode in childModelNodes)
		{
			TreeTableViewNode treeTableViewNode = new TreeTableViewNode();
			treeTableViewNode.Collapse();
			_nodeToModel[treeTableViewNode] = childModelNode;
			_modelToNode[childModelNode] = treeTableViewNode;
			UpdateModelNode(childModelNode, null);
			lList.Add(treeTableViewNode);
		}
		if (viewNode != null)
		{
			viewNode.Nodes.InsertRange(nChildIndex, lList);
		}
		else
		{
			Nodes.InsertRange(nChildIndex, lList);
		}
		foreach (ITreeTableNode childModelNode2 in childModelNodes)
		{
			if (childModelNode2.HasChildren)
			{
				TreeTableViewNode treeTableViewNode2 = new TreeTableViewNode();
				treeTableViewNode2.CellValues.Placeholder = true;
				TreeTableViewNode node = treeTableViewNode2;
				_modelToNode[childModelNode2].Nodes.Add(node);
			}
		}
	}

	private void InvalidateCachedColumnInfo()
	{
		for (int i = 0; i < _columnAttributes.Length; i++)
		{
			_columnAttributes[i].CachedX = -1;
			_columnAttributes[i].CachedWidth = -1;
		}
	}

	private void InvokeListeningMethod(string stListeningMethod)
	{
		if (s_treeViewEventListeners == null || string.IsNullOrEmpty(stListeningMethod))
		{
			return;
		}
		foreach (object s_treeViewEventListener in s_treeViewEventListeners)
		{
			try
			{
				MethodInfo method = typeof(ITreeTableViewEventListener).GetMethod(stListeningMethod);
				if (method != null)
				{
					object[] parameters = new object[1] { this };
					method.Invoke(s_treeViewEventListener, parameters);
				}
			}
			catch
			{
			}
		}
	}

	public void InvokeNode(TreeTableViewNode node, int nModelColumnIndex)
	{
		DeselectAll();
		SetSelected(node, bSelected: true);
		HandleDoubleClick(null, EventArgs.Empty);
	}

	private bool InvokeShallOpenToolTip()
	{
		if (s_treeViewEventListeners != null)
		{
			MethodInfo method = typeof(ITreeTableViewEventListener).GetMethod("ShallOpenToolTip");
			if (method != null)
			{
				foreach (object s_treeViewEventListener in s_treeViewEventListeners)
				{
					try
					{
						if (!(bool)method.Invoke(s_treeViewEventListener, new object[0]))
						{
							return false;
						}
					}
					catch
					{
					}
				}
			}
		}
		return true;
	}

	private bool IsCellEditable(TreeTableViewNode node, int nModelColumnIndex)
	{
		return GetModelNode(node)?.IsEditable(nModelColumnIndex) ?? true;
	}

	public bool IsColumnEditable(int nModelColumnIndex)
	{
		return GetColumnAttributes(nModelColumnIndex).Editable;
	}

	internal bool IsEditing(TreeTableViewNode node, int nModelColumnIndex)
	{
		if (node == _focusedNode && nModelColumnIndex == _nFocusedModelColumnIndex)
		{
			return _listView.EditControl != null;
		}
		return false;
	}

	internal bool IsSelected(TreeTableViewNode node)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem != null && listViewItem.Index >= 0 && listViewItem.Index < _listView.ItemList.Count)
		{
			return _listView.SelectedItemList.Contains(listViewItem);
		}
		return false;
	}

	private TreeTableViewNode Item2Node(ListViewItem item)
	{
		if (item == null)
		{
			return null;
		}
		return (TreeTableViewNode)item.Tag;
	}

	private ListViewItem Node2Item(TreeTableViewNode node)
	{
		return node?.Item;
	}

	internal void NodeInserted(int nIndex, TreeTableViewNode node)
	{
		if (!node.Visible)
		{
			return;
		}
		try
		{
			BeginUpdate();
			TreeTableViewNode treeTableViewNode = node.Parent;
			int nIndex2;
			if (nIndex == 0)
			{
				nIndex2 = ((node.Parent != null) ? (_listView.ItemList.IndexOf(Node2Item(node.Parent)) + 1) : 0);
			}
			else if (treeTableViewNode == null && nIndex == _listView.ItemList.Count)
			{
				nIndex2 = nIndex;
			}
			else
			{
				TreeTableViewNode prevNode = node.PrevNode;
				nIndex2 = GetLastFlatChildIndex(prevNode) + 1;
			}
			InsertFlat(nIndex2, node);
			for (int i = 0; i < node.Nodes.Count; i++)
			{
				NodeInserted(i, node.Nodes[i]);
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	internal void NodeRemoved(TreeTableViewNode node)
	{
		_selNodes = null;
		try
		{
			int num = -1;
			BeginUpdate();
			if (node.Visible)
			{
				if (node.Selected && _listView.SelectedItemList.Count == 1)
				{
					ListViewItem listViewItem = Node2Item(node);
					int num2 = _listView.ItemList.IndexOf(listViewItem);
					if (listViewItem != null)
					{
						num = ((num2 + 1 != _listView.ItemList.Count) ? num2 : (num2 - 1));
					}
				}
				foreach (TreeTableViewNode node4 in node.Nodes)
				{
					NodeRemoved(node4);
				}
				RemoveFlat(-1, node);
			}
			else
			{
				foreach (TreeTableViewNode node5 in node.Nodes)
				{
					NodeRemoved(node5);
				}
			}
			ITreeTableNode modelNode = GetModelNode(node);
			_nodeToModel.Remove(node);
			if (modelNode != null)
			{
				_modelToNode.Remove(modelNode);
			}
			if (num >= 0 && _listView.ItemList.Count > 0)
			{
				num = Math.Min(num, _listView.ItemList.Count - 1);
				ListViewItem item = _listView.ItemList[num];
				TreeTableViewNode treeTableViewNode = Item2Node(item);
				if (treeTableViewNode != null)
				{
					treeTableViewNode.Selected = true;
					treeTableViewNode.Focus(GetModelColumnIndex(0));
				}
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	internal void NodeReplaced(int nIndex, TreeTableViewNode oldNode, TreeTableViewNode newNode)
	{
		try
		{
			BeginUpdate();
			NodeRemoved(oldNode);
			NodeInserted(nIndex, newNode);
		}
		finally
		{
			EndUpdate();
		}
	}

	private void NodesCleared(TreeTableViewNode[] treeTableViewNode)
	{
		try
		{
			BeginUpdate();
			_listView.ItemList.Clear();
			_focusedNode = null;
			_nFocusedModelColumnIndex = -1;
			_selNodes = null;
			_nodeToModel.Clear();
			_modelToNode.Clear();
			_hasLevelAfterNodeCache.Clear();
			_hasLevelBeforeNodeCache.Clear();
		}
		finally
		{
			EndUpdate();
		}
	}

	private void NodesInserted(int nIndex, IEnumerable<TreeTableViewNode> nodes)
	{
		bool flag = false;
		TreeTableViewNode treeTableViewNode = null;
		using (IEnumerator<TreeTableViewNode> enumerator = nodes.GetEnumerator())
		{
			if (enumerator.MoveNext())
			{
				TreeTableViewNode current = enumerator.Current;
				flag = current.Visible;
				treeTableViewNode = current.Parent;
			}
		}
		if (!flag)
		{
			return;
		}
		try
		{
			BeginUpdate();
			int nIndex2;
			if (nIndex == 0)
			{
				nIndex2 = ((treeTableViewNode != null) ? (_listView.ItemList.IndexOf(Node2Item(treeTableViewNode)) + 1) : 0);
			}
			else if (treeTableViewNode == null && nIndex == _listView.ItemList.Count)
			{
				nIndex2 = nIndex;
			}
			else
			{
				TreeTableViewNode node = DerivePreviousNode(nodes);
				nIndex2 = GetLastFlatChildIndex(node) + 1;
			}
			InsertFlat(nIndex2, nodes);
			foreach (TreeTableViewNode node2 in nodes)
			{
				NodesInserted(0, node2.Nodes);
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	protected virtual void OnAfterCollapse(TreeTableViewEventArgs e)
	{
		if (this.AfterCollapse != null)
		{
			this.AfterCollapse(this, e);
		}
	}

	protected virtual void OnAfterEdit(TreeTableViewEditEventArgs e)
	{
		if (this.AfterEdit != null)
		{
			this.AfterEdit(this, e);
		}
	}

	protected virtual void OnAfterEditAccepted(TreeTableViewEditEventArgs e)
	{
		if (this.AfterEditAccepted != null)
		{
			this.AfterEditAccepted(this, e);
		}
	}

	protected virtual void OnAfterEditCancelled(TreeTableViewEditEventArgs e)
	{
		if (this.AfterEditCancelled != null)
		{
			this.AfterEditCancelled(this, e);
		}
	}

	protected virtual void OnAfterExpand(TreeTableViewEventArgs e)
	{
		if (this.AfterExpand != null)
		{
			this.AfterExpand(this, e);
		}
	}

	protected override void OnBackColorChanged(EventArgs e)
	{
		base.OnBackColorChanged(e);
		_backgroundBrush = new SolidBrush(BackColor);
		Repaint();
	}

	protected virtual void OnBeforeCollapse(TreeTableViewCancelEventArgs e)
	{
		if (this.BeforeCollapse != null)
		{
			this.BeforeCollapse(this, e);
		}
	}

	protected virtual void OnBeforeEdit(TreeTableViewEditEventArgs e)
	{
		if (this.BeforeEdit != null)
		{
			this.BeforeEdit(this, e);
		}
	}

	protected virtual void OnBeforeExpand(TreeTableViewCancelEventArgs e)
	{
		if (this.BeforeExpand != null)
		{
			this.BeforeExpand(this, e);
		}
	}

	private void OnCleared(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		NodesCleared(e.Nodes);
		TreeTableViewNode[] nodes = e.Nodes;
		for (int i = 0; i < nodes.Length; i++)
		{
			nodes[i].Owner = null;
		}
	}

	protected virtual void OnColumnClick(ColumnClickEventArgs e)
	{
		if (this.ColumnClick != null)
		{
			this.ColumnClick(this, e);
		}
	}

	protected virtual void OnColumnDblClick(ColumnClickEventArgs e)
	{
		if (this.ColumnDblClick != null)
		{
			this.ColumnDblClick(this, e);
		}
	}

	protected virtual void OnColumnRClick(MouseEventArgs e)
	{
		if (this.ColumnRClick != null)
		{
			this.ColumnRClick(this, e);
		}
	}

	protected virtual void OnColumnWidthChanged(EventArgs e)
	{
		if (this.ColumnWidthChanged != null)
		{
			this.ColumnWidthChanged(this, e);
		}
	}

	protected virtual void OnColumnWidthChanging(ColumnWidthChangingEventArgs e)
	{
		if (this.ColumnWidthChanging != null)
		{
			this.ColumnWidthChanging(this, e);
		}
	}

	protected virtual void OnFocusedColumnChanged(EventArgs e)
	{
		if (InSelect)
		{
			_bFocusedColumnChanged = true;
		}
		else
		{
			_bQueueFocusedColumnChanged = true;
		}
	}

	protected override void OnGotFocus(EventArgs e)
	{
		if (_listView.Focused)
		{
			base.OnGotFocus(e);
		}
		else
		{
			_listView.Focus();
		}
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_bHandleDestroyed = false;
		_selNodes = null;
		s_timer.Tick += OnTick;
		if (_model != null)
		{
			_model.ColumnsChanged -= OnModelColumnsChanged;
			_model.Inserted -= OnModelInserted;
			_model.Removed -= OnModelRemoved;
			_model.StructureChanged -= OnModelStructureChanged;
			_model.Changed -= OnModelChanged;
			_model.ColumnsChanged += OnModelColumnsChanged;
			_model.Inserted += OnModelInserted;
			_model.Removed += OnModelRemoved;
			_model.StructureChanged += OnModelStructureChanged;
			_model.Changed += OnModelChanged;
		}
		if (_listView != null)
		{
			_listView.Click += HandleClick;
			_listView.ColumnClick += HandleColumnClick;
			_listView.DoubleClick += HandleDoubleClick;
			_listView.DragDrop += HandleDragDrop;
			_listView.DragEnter += HandleDragEnter;
			_listView.DragLeave += HandleDragLeave;
			_listView.DragOver += HandleDragOver;
			_listView.Enter += HandleEnter;
			_listView.GiveFeedback += HandleGiveFeedback;
			_listView.GotFocus += HandleGotFocus;
			_listView.ColumnRButtonClick += HandleColumnRClick;
			_listView.ColumnWidthChanging += HandleColumnWidthChanging;
			_listView.ItemActivate += HandleItemActivate;
			_listView.ItemDrag += HandleItemDrag;
			_listView.KeyDown += HandleKeyDown;
			_listView.KeyPress += HandleKeyPress;
			_listView.KeyUp += HandleKeyUp;
			_listView.LostFocus += HandleLostFocus;
			_listView.MouseDown += HandleMouseDown;
			_listView.MouseEnter += HandleMouseEnter;
			_listView.MouseHover += HandleMouseHover;
			_listView.MouseLeave += HandleMouseLeave;
			_listView.MouseMove += HandleMouseMove;
			_listView.MouseUp += HandleMouseUp;
			_listView.MouseWheel += HandleMouseWheel;
			_listView.QueryContinueDrag += HandleQueryContinueDrag;
			_listView.SelectedIndexChanged += HandleSelectedIndexChanged;
			if (_listView.SelectedItemList.Count > 0)
			{
				OnSelectionChanged(EventArgs.Empty);
			}
		}
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		_bHandleDestroyed = true;
		s_timer.Tick -= OnTick;
		if (_model != null)
		{
			_model.ColumnsChanged -= OnModelColumnsChanged;
			_model.Inserted -= OnModelInserted;
			_model.Removed -= OnModelRemoved;
			_model.StructureChanged -= OnModelStructureChanged;
			_model.Changed -= OnModelChanged;
		}
		if (_listView != null)
		{
			_listView.Click -= HandleClick;
			_listView.ColumnClick -= HandleColumnClick;
			_listView.DoubleClick -= HandleDoubleClick;
			_listView.DragDrop -= HandleDragDrop;
			_listView.DragEnter -= HandleDragEnter;
			_listView.DragLeave -= HandleDragLeave;
			_listView.DragOver -= HandleDragOver;
			_listView.Enter -= HandleEnter;
			_listView.GiveFeedback -= HandleGiveFeedback;
			_listView.GotFocus -= HandleGotFocus;
			_listView.ColumnRButtonClick -= HandleColumnRClick;
			_listView.ColumnWidthChanging -= HandleColumnWidthChanging;
			_listView.ItemActivate -= HandleItemActivate;
			_listView.ItemDrag -= HandleItemDrag;
			_listView.KeyDown -= HandleKeyDown;
			_listView.KeyPress -= HandleKeyPress;
			_listView.KeyUp -= HandleKeyUp;
			_listView.Leave -= HandleLeave;
			_listView.LostFocus -= HandleLostFocus;
			_listView.MouseDown -= HandleMouseDown;
			_listView.MouseEnter -= HandleMouseEnter;
			_listView.MouseHover -= HandleMouseHover;
			_listView.MouseLeave -= HandleMouseLeave;
			_listView.MouseMove -= HandleMouseMove;
			_listView.MouseUp -= HandleMouseUp;
			_listView.MouseWheel -= HandleMouseWheel;
			_listView.QueryContinueDrag -= HandleQueryContinueDrag;
			_listView.SelectedIndexChanged -= HandleSelectedIndexChanged;
		}
	}

	private void OnModelChanged(object sender, TreeTableModelEventArgs e)
	{
		if (base.InvokeRequired)
		{
			Invoke((TreeTableModelEventHandler)delegate(object sender1, TreeTableModelEventArgs e1)
			{
				UpdateModelNode(e1.Child, e1);
			});
		}
		else
		{
			UpdateModelNode(e.Child, e);
		}
	}

	private void OnModelColumnsChanged(object sender, EventArgs e)
	{
		if (base.InvokeRequired)
		{
			Invoke(new Action(RebuildFromModel));
		}
		else
		{
			RebuildFromModel();
		}
	}

	private void OnModelInserted(object sender, TreeTableModelEventArgs e)
	{
		if (base.InvokeRequired)
		{
			Invoke((TreeTableModelEventHandler)delegate(object sender1, TreeTableModelEventArgs e1)
			{
				InsertModelNode(e1.Parent, e1.ChildIndex, e1.Child);
			});
		}
		else
		{
			InsertModelNode(e.Parent, e.ChildIndex, e.Child);
		}
	}

	private void OnModelRemoved(object sender, TreeTableModelEventArgs e)
	{
		if (base.InvokeRequired)
		{
			Invoke((TreeTableModelEventHandler)delegate(object sender1, TreeTableModelEventArgs e1)
			{
				RemoveModelNode(e1.Parent, e1.ChildIndex, e1.Child);
			});
		}
		else
		{
			RemoveModelNode(e.Parent, e.ChildIndex, e.Child);
		}
	}

	private void OnModelStructureChanged(object sender, TreeTableModelEventArgs e)
	{
		if (base.InvokeRequired)
		{
			Invoke((TreeTableModelEventHandler)delegate(object sender1, TreeTableModelEventArgs e1)
			{
				OnModelStructureChanged(sender1, e1);
			});
			return;
		}
		LHashSet<ITreeTableNode> hsStoredSelectedNodes = _hsStoredSelectedNodes;
		LHashSet<ITreeTableNode> hsStoredExpandedNodes = _hsStoredExpandedNodes;
		try
		{
			_hsStoredExpandedNodes = new LHashSet<ITreeTableNode>();
			_hsStoredSelectedNodes = new LHashSet<ITreeTableNode>();
			BeginUpdate();
			if (_bAutoRestoreSelection)
			{
				StoreExpandedNodes();
				StoreSelectedNodes();
			}
			else if (SelectedNodes.Count > 0)
			{
				_bSelectionChanged = true;
			}
			ITreeTableNode treeTableNode = e.Parent;
			TreeTableViewNode viewNode = GetViewNode(treeTableNode);
			if (treeTableNode != null && viewNode != null)
			{
				if (viewNode.Nodes.Count != 1 || !viewNode.Nodes[0].CellValues.Placeholder)
				{
					viewNode.Nodes.Clear();
					int childCount = treeTableNode.ChildCount;
					for (int i = 0; i < childCount; i++)
					{
						InsertModelNode(treeTableNode, i, treeTableNode.GetChild(i));
					}
				}
			}
			else
			{
				RebuildNodesFromModel();
			}
			if (_bAutoRestoreSelection)
			{
				RestoreExpandedNodes();
				RestoreSelectedNodes();
			}
		}
		finally
		{
			_hsStoredExpandedNodes = hsStoredExpandedNodes;
			_hsStoredSelectedNodes = hsStoredSelectedNodes;
			EndUpdate();
		}
	}

	protected virtual void OnNodeActivate(EventArgs e)
	{
		if (this.NodeActivate != null)
		{
			this.NodeActivate(this, e);
		}
	}

	protected virtual void OnNodeDrag(TreeTableViewDragEventArgs e)
	{
		if (this.NodeDrag != null)
		{
			this.NodeDrag(this, e);
		}
	}

	private void OnNodesInserted(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		bool flag = true;
		for (int i = 0; i < e.Nodes.Length; i++)
		{
			int num = e.Indices[i];
			TreeTableViewNode obj = e.Nodes[i];
			if (obj.Owner != null)
			{
				throw new InvalidOperationException("The node is already associated with another collection.");
			}
			obj.Owner = Nodes;
			if (i > 0 && num != e.Indices[i - 1] + 1)
			{
				flag = false;
			}
		}
		if (flag && e.Indices.Length != 0)
		{
			NodesInserted(e.Indices[0], e.Nodes);
			return;
		}
		for (int j = 0; j < e.Nodes.Length; j++)
		{
			TreeTableViewNode node = e.Nodes[j];
			int nIndex = e.Indices[j];
			NodeInserted(nIndex, node);
		}
	}

	private void OnNodesRemoved(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		TreeTableViewNode[] nodes = e.Nodes;
		foreach (TreeTableViewNode treeTableViewNode in nodes)
		{
			NodeRemoved(treeTableViewNode);
			treeTableViewNode.Owner = null;
		}
	}

	private void OnNodesReplaced(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		for (int i = 0; i < e.Nodes.Length; i++)
		{
			TreeTableViewNode treeTableViewNode = e.Nodes[i];
			TreeTableViewNode treeTableViewNode2 = e.OldNodes[i];
			int nIndex = e.Indices[i];
			if (treeTableViewNode.Owner != null)
			{
				throw new InvalidOperationException("The node is already associated with another collection.");
			}
			treeTableViewNode.Owner = Nodes;
			NodeReplaced(nIndex, treeTableViewNode2, treeTableViewNode);
			treeTableViewNode2.Owner = null;
		}
	}

	protected virtual void OnScroll(EventArgs e)
	{
		if (this.Scroll != null)
		{
			this.Scroll(this, e);
		}
	}

	protected virtual void OnSelectionChanged(EventArgs e)
	{
		_selNodes = null;
		if (InSelect)
		{
			_bSelectionChanged = true;
		}
		else
		{
			_bQueueSelectionChanged = true;
		}
	}

	protected override void OnSystemColorsChanged(EventArgs e)
	{
		base.OnSystemColorsChanged(e);
		UpdateGdiObjects();
		Repaint();
	}

	private void OnTick(object sender, EventArgs e)
	{
		if (_bHandleDestroyed)
		{
			return;
		}
		if (_bQueueSelectionChanged)
		{
			_bQueueSelectionChanged = false;
			if (this.SelectionChanged != null)
			{
				this.SelectionChanged(this, EventArgs.Empty);
			}
		}
		if (_bQueueFocusedColumnChanged)
		{
			_bQueueFocusedColumnChanged = false;
			if (this.FocusedColumnChanged != null)
			{
				this.FocusedColumnChanged(this, EventArgs.Empty);
			}
		}
		if (_bQueueScroll)
		{
			_bQueueScroll = false;
			if (this.Scroll != null)
			{
				this.Scroll(this, EventArgs.Empty);
			}
		}
		if (_delayedEndEditorErrorHandler != null)
		{
			DelayedEndEditErrorHandler delayedEndEditorErrorHandler = _delayedEndEditorErrorHandler;
			_delayedEndEditorErrorHandler = null;
			delayedEndEditorErrorHandler.Handle();
		}
		if (_delayedMoveColumnHandler != null)
		{
			DelayedMoveColumnHandler delayedMoveColumnHandler = _delayedMoveColumnHandler;
			_delayedMoveColumnHandler = null;
			delayedMoveColumnHandler.Handle();
		}
		if (_listView.IsDisposed)
		{
			return;
		}
		Point pt = _listView.PointToClient(Control.MousePosition);
		if (_nDelayBeginEdit >= 0 && _rectDelayBeginEdit.Contains(pt) && DateTime.Now.Ticks - _nDelayBeginEdit > 10000 * SystemInformation.DoubleClickTime && _focusedNode != null && _nFocusedModelColumnIndex >= 0)
		{
			_nDelayBeginEdit = -1L;
			_rectDelayBeginEdit = Rectangle.Empty;
			if (_focusedNode.View == null)
			{
				int nModelColumnIndex;
				TreeTableViewNode nodeAt = GetNodeAt(pt.X, pt.Y, out nModelColumnIndex);
				if (nodeAt != null && nModelColumnIndex != -1)
				{
					_focusedNode = nodeAt;
					_nFocusedModelColumnIndex = nModelColumnIndex;
				}
			}
			BeginEdit(_focusedNode, _nFocusedModelColumnIndex);
		}
		if (_currentHoverPosition == _currentMousePosition)
		{
			if (!_bHovered && _bWindowInFront && DateTime.Now.Ticks - _hoverStartTicks >= 2500000)
			{
				if (InvokeShallOpenToolTip())
				{
					HandleMouseHover();
					_bHovered = true;
				}
				else
				{
					_hoverStartTicks = DateTime.Now.Ticks;
				}
			}
		}
		else
		{
			_currentHoverPosition = _currentMousePosition;
			_hoverStartTicks = DateTime.Now.Ticks;
			_bHovered = false;
		}
	}

	private void RebuildFromModel()
	{
		try
		{
			BeginUpdate();
			if (Model != null)
			{
				_listView.Columns.Clear();
				int columnCount = Model.ColumnCount;
				_columnIndexMapper = new ColumnIndexMapper(Model);
				for (int i = 0; i < columnCount; i++)
				{
					string columnName = Model.GetColumnName(i);
					HorizontalAlignment columnAlignment = Model.GetColumnAlignment(i);
					ITreeTableViewRenderer columnRenderer = Model.GetColumnRenderer(i);
					ITreeTableViewEditor columnEditor = Model.GetColumnEditor(i);
					bool bEditable = Model.IsColumnEditable(i);
					ColumnHeader value = new ColumnHeader
					{
						Text = columnName,
						TextAlign = columnAlignment,
						Tag = i
					};
					_listView.Columns.Add(value);
					SetColumnRenderer(i, columnRenderer);
					SetColumnEditor(i, columnEditor);
					SetColumnEditable(i, bEditable);
				}
				RebuildNodesFromModel();
			}
			else
			{
				Clear();
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	private void RebuildNodesFromModel()
	{
		Nodes.Clear();
		int childCount = Model.Sentinel.ChildCount;
		LList<ITreeTableNode> lList = new LList<ITreeTableNode>();
		for (int i = 0; i < childCount; i++)
		{
			ITreeTableNode child = Model.Sentinel.GetChild(i);
			lList.Add(child);
		}
		InsertModelNodes(null, 0, lList);
	}

	public static void RegisterEventListener(object frame)
	{
		if (s_treeViewEventListeners != null)
		{
			s_treeViewEventListeners.Add(frame);
		}
	}

	internal void RemoveFlat(int nIndex, TreeTableViewNode node)
	{
		try
		{
			BeginUpdate();
			ListViewItem listViewItem = Node2Item(node);
			listViewItem.Tag = null;
			node.Item = null;
			if (node == _focusedNode)
			{
				_focusedNode = null;
				_nFocusedModelColumnIndex = -1;
			}
			if (nIndex >= 0)
			{
				_listView.ItemList.RemoveAt(nIndex);
			}
			else
			{
				_listView.ItemList.Remove(listViewItem);
			}
		}
		finally
		{
			EndUpdate();
		}
		if (_bKeepColumnWidthsAdjusted)
		{
			AdjustColumnWidths();
		}
	}

	internal void RemoveFlat(int nIndex, int nLength)
	{
		try
		{
			BeginUpdate();
			for (int i = 0; i < nLength; i++)
			{
				ListViewItem listViewItem = _listView.ItemList[nIndex + i];
				TreeTableViewNode treeTableViewNode = Item2Node(listViewItem);
				if (treeTableViewNode == _focusedNode)
				{
					_focusedNode = null;
					_nFocusedModelColumnIndex = -1;
				}
				listViewItem.Tag = null;
				treeTableViewNode.Item = null;
			}
			_listView.ItemList.RemoveRange(nIndex, nLength);
		}
		finally
		{
			EndUpdate();
		}
		if (_bKeepColumnWidthsAdjusted)
		{
			AdjustColumnWidths();
		}
	}

	private void RemoveModelNode(ITreeTableNode parentModelNode, int nChildIndex, ITreeTableNode childModelNode)
	{
		if (GetViewNode(childModelNode) != null)
		{
			if (parentModelNode == null)
			{
				Nodes.RemoveAt(nChildIndex);
			}
			else
			{
				GetViewNode(parentModelNode)?.Nodes.RemoveAt(nChildIndex);
			}
		}
	}

	public void Repaint()
	{
		_listView.Invalidate();
	}

	internal void Repaint(TreeTableViewNode node)
	{
		if (_nUpdateCount > 0)
		{
			_listView.Invalidate();
			return;
		}
		Rectangle bounds = node.Bounds;
		_listView.Invalidate(bounds);
	}

	public void RestoreExpandedNodes()
	{
		try
		{
			BeginUpdate();
			for (int i = 0; i < _listView.ItemList.Count; i++)
			{
				TreeTableViewNode nodeAtRow = GetNodeAtRow(i);
				if (nodeAtRow == null)
				{
					continue;
				}
				ITreeTableNode modelNode = GetModelNode(nodeAtRow);
				if (modelNode != null)
				{
					bool flag = _hsStoredExpandedNodes.Contains(modelNode);
					if (nodeAtRow.Expanded && !flag)
					{
						nodeAtRow.CollapseAll();
					}
					else if (!nodeAtRow.Expanded && flag)
					{
						nodeAtRow.Expand();
					}
				}
			}
			if (_iStoredTopNodeIndex < _listView.ItemList.Count)
			{
				TreeTableViewNode treeTableViewNode = Item2Node(_listView.ItemList[_iStoredTopNodeIndex]);
				if (treeTableViewNode != null)
				{
					TopNode = treeTableViewNode;
				}
			}
		}
		catch
		{
		}
		finally
		{
			EndUpdate();
		}
	}

	public void RestoreSelectedNodes()
	{
		try
		{
			BeginUpdate();
			LList<TreeTableViewNode> lList = new LList<TreeTableViewNode>();
			foreach (TreeTableViewNode selectedNode in SelectedNodes)
			{
				ITreeTableNode modelNode = GetModelNode(selectedNode);
				if (modelNode != null && !_hsStoredSelectedNodes.Contains(modelNode))
				{
					lList.Add(selectedNode);
				}
			}
			foreach (TreeTableViewNode item in lList)
			{
				item.Selected = false;
			}
			foreach (ITreeTableNode hsStoredSelectedNode in _hsStoredSelectedNodes)
			{
				TreeTableViewNode viewNode = GetViewNode(hsStoredSelectedNode);
				if (viewNode != null && !viewNode.Selected)
				{
					viewNode.Selected = true;
				}
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	internal void ScrollIntoView(TreeTableViewNode node, int nModelColumnIndex)
	{
		ListViewItem listViewItem = Node2Item(node);
		if (listViewItem == null)
		{
			return;
		}
		int num = _listView.ItemList.IndexOf(listViewItem);
		ListViewItem topItem = _listView.TopItem;
		if (num >= 0)
		{
			_listView.EnsureVisible(num);
		}
		if (_listView.TopItem != topItem)
		{
			_bQueueScroll = true;
		}
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		if (!base.Bounds.IntersectsWith(bounds))
		{
			int left = bounds.Left;
			int right = bounds.Right;
			int num2 = base.Width - SystemInformation.VerticalScrollBarWidth - 2 * SystemInformation.Border3DSize.Width;
			if (left < 0)
			{
				User32.SendMessage(_listView.Handle, 4116, (uint)left, 0u);
			}
			else if (right > num2 && right - left < num2)
			{
				User32.SendMessage(_listView.Handle, 4116, (uint)(right - base.Width + SystemInformation.VerticalScrollBarWidth + 1), 0u);
			}
		}
	}

	[DllImport("user32.dll")]
	private static extern IntPtr SendMessage(IntPtr Handle, int msg, int wParam, ref HDITEM lParam);

	[DllImport("user32.dll")]
	private static extern IntPtr SendMessage(IntPtr Handle, int msg, IntPtr wParam, IntPtr lParam);

	public void SetColumnEditable(int nModelColumnIndex, bool bEditable)
	{
		GetColumnAttributes(nModelColumnIndex).Editable = bEditable;
	}

	public void SetColumnEditor(int nModelColumnIndex, ITreeTableViewEditor Editor)
	{
		GetColumnAttributes(nModelColumnIndex).Editor = Editor;
	}

	public void SetColumnHeaderSortOrderIcon(int nModelColumnIndex, SortOrder sortOrder)
	{
		if (nModelColumnIndex < 0 || nModelColumnIndex >= _listView.Columns.Count)
		{
			throw new ArgumentOutOfRangeException("nColumnIndex");
		}
		HDITEM hDITEM = default(HDITEM);
		hDITEM.mask = HDI_FORMAT;
		HDITEM lParam = hDITEM;
		switch (_listView.Columns[GetViewColumnIndex(nModelColumnIndex)].TextAlign)
		{
		case HorizontalAlignment.Right:
			lParam.fmt = HDF_RIGHT | HDF_STRING;
			break;
		case HorizontalAlignment.Center:
			lParam.fmt = HDF_CENTER | HDF_STRING | HDF_BITMAP_ON_RIGHT;
			break;
		default:
			lParam.fmt = HDF_LEFT | HDF_STRING | HDF_BITMAP_ON_RIGHT;
			break;
		}
		switch (sortOrder)
		{
		case SortOrder.Descending:
			lParam.fmt |= HDF_SORTDOWN;
			break;
		case SortOrder.Ascending:
			lParam.fmt |= HDF_SORTUP;
			break;
		}
		SendMessage(SendMessage(_listView.Handle, LVM_GETHEADER, IntPtr.Zero, IntPtr.Zero), HDM_SETITEM, GetViewColumnIndex(nModelColumnIndex), ref lParam);
	}

	public void SetColumnRenderer(int nModelColumnIndex, ITreeTableViewRenderer renderer)
	{
		GetColumnAttributes(nModelColumnIndex).Renderer = renderer;
	}

	public void SetEditPositionOffset(TreeTableViewNode viewNode, int nModelColumnIndex, long lPositionOffset, bool bCancelEdit)
	{
		if (viewNode != null)
		{
			if (_listView.EditControl != null && _focusedNode == viewNode && _nFocusedModelColumnIndex == nModelColumnIndex)
			{
				ITreeTableViewEditor columnEditor = GetColumnEditor(nModelColumnIndex);
				if (lPositionOffset != 0L && columnEditor is ITreeTableViewEditor2)
				{
					((ITreeTableViewEditor2)columnEditor).SetPositionOffset(lPositionOffset, _listView.EditControl);
				}
			}
			else if (EndEdit(bCancelEdit))
			{
				viewNode.Selected = true;
				viewNode.Focus(nModelColumnIndex);
				viewNode.EnsureVisible(nModelColumnIndex);
				if (viewNode.View != null)
				{
					BeginEdit(viewNode, nModelColumnIndex, '\0', lPositionOffset, onlyForSelection: true);
				}
			}
		}
		else if (bCancelEdit)
		{
			EndEdit(bCancel: true);
		}
	}

	internal void SetSelected(TreeTableViewNode node, bool bSelected)
	{
		try
		{
			BeginUpdate();
			ListViewItem listViewItem = Node2Item(node);
			if (listViewItem == null)
			{
				node.EnsureVisible(GetModelColumnIndex(0));
				listViewItem = Node2Item(node);
			}
			if (listViewItem != null)
			{
				listViewItem.Selected = bSelected;
			}
		}
		finally
		{
			EndUpdate(adjustColumnWidths: false);
		}
	}

	public void SetViewColumnIndices(int[] viewColumnIndices)
	{
		if (!AllowColumnReorder)
		{
			throw new InvalidOperationException("This method must not be called if AllowColumnReorder is set to false.");
		}
		if (viewColumnIndices == null)
		{
			throw new ArgumentNullException("viewColumnIndices");
		}
		if (viewColumnIndices.Length != Columns2.Count)
		{
			throw new ArgumentException("The length of the array must be equal to the number of columns.");
		}
		for (int i = 0; i < viewColumnIndices.Length; i++)
		{
			if (Array.IndexOf(viewColumnIndices, i) < 0)
			{
				throw new ArgumentException("Every view index from 0 to Columns2.Count - 1 must appear exactly once in the array.");
			}
		}
		for (int j = 0; j < viewColumnIndices.Length; j++)
		{
			_columnIndexMapper.SetViewIndex(j, viewColumnIndices[j]);
		}
		try
		{
			BeginUpdate();
			List<ColumnHeader> list = new List<ColumnHeader>();
			foreach (ColumnHeader column in _listView.Columns)
			{
				list.Add(column);
			}
			_listView.Columns.Clear();
			for (int k = 0; k < viewColumnIndices.Length; k++)
			{
				int modelColumnIndex = _columnIndexMapper.GetModelIndex(k);
				ColumnHeader value = list.Find((ColumnHeader h) => (int)h.Tag == modelColumnIndex);
				_listView.Columns.Add(value);
			}
			InvalidateCachedColumnInfo();
		}
		finally
		{
			EndUpdate();
		}
	}

	public void StoreExpandedNodes()
	{
		_hsStoredExpandedNodes.Clear();
		_iStoredTopNodeIndex = 0;
		ListViewItem topItem = _listView.TopItem;
		if (topItem != null)
		{
			_iStoredTopNodeIndex = _listView.ItemList.IndexOf(topItem);
		}
		int count = _listView.ItemList.Count;
		for (int i = 0; i < count; i++)
		{
			TreeTableViewNode nodeAtRow = GetNodeAtRow(i);
			if (nodeAtRow != null && nodeAtRow.Expanded)
			{
				ITreeTableNode modelNode = GetModelNode(nodeAtRow);
				if (modelNode != null)
				{
					_hsStoredExpandedNodes.Add(modelNode);
				}
			}
		}
	}

	public void StoreSelectedNodes()
	{
		_hsStoredSelectedNodes.Clear();
		for (int i = 0; i < SelectedNodes.Count; i++)
		{
			ITreeTableNode modelNode = GetModelNode(SelectedNodes[i]);
			if (modelNode != null)
			{
				_hsStoredSelectedNodes.Add(modelNode);
			}
		}
	}

	private static void UpdateGdiObjects()
	{
		s_plusMinusLinePen = new Pen(new HatchBrush(HatchStyle.Percent50, Color.DarkGray, ColorHelper.GetVSNetBackgroundColor()));
		s_gridLineColor = ColorHelper.CalculateColor(SystemColors.WindowText, ColorHelper.GetVSNetBackgroundColor(), 30);
		s_gridLinePen = new Pen(s_gridLineColor);
		s_focusPen = new Pen(SystemColors.Highlight);
		s_activeSelectionBrush = new SolidBrush(ColorHelper.GetVSNetSelectionColor());
		s_inactiveSelectionBrush = new SolidBrush(Color.FromArgb(217, 217, 217));
	}

	private void UpdateIncrementalSearchStrings(TreeTableViewNode viewNode)
	{
		if (_bNoSearchStrings)
		{
			return;
		}
		ListViewItem listViewItem = Node2Item(viewNode);
		if (listViewItem != null && viewNode.CellValues.Count > 0)
		{
			string text = GetColumnRenderer(GetModelColumnIndex(0)).GetStringRepresentation(viewNode, 0) + "                                                                          ";
			if (text != listViewItem.SubItems[0].Text)
			{
				listViewItem.SubItems[0].Text = text;
			}
		}
	}

	private void UpdateModelNode(ITreeTableNode modelNode, TreeTableModelEventArgs e)
	{
		TreeTableViewNode viewNode = GetViewNode(modelNode, e);
		int columnCount = Model.ColumnCount;
		if (viewNode == null)
		{
			return;
		}
		try
		{
			BeginUpdate();
			viewNode.CellValues.Clear();
			for (int i = 0; i < columnCount; i++)
			{
				object value = modelNode.GetValue(i);
				viewNode.CellValues.Add(value);
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	[DllImport("user32.dll")]
	private static extern IntPtr WindowFromPoint(POINT point);

	protected override void WndProc(ref Message m)
	{
		if (m.Msg == 61 && m.LParam == new IntPtr(-25))
		{
			m.Result = AutomationInteropProvider.ReturnRawElementProvider(base.Handle, m.WParam, m.LParam, Provider);
		}
		else
		{
			base.WndProc(ref m);
		}
	}

	public int GetTopNodeIndex()
	{
		if (_listView != null)
		{
			return _listView.TopItem.Index;
		}
		return 0;
	}

	public void ScrollToDesignated(int index)
	{
		if (_listView != null && _listView.ItemList.Count > index)
		{
			ListViewItem listViewItem = _listView.ItemList[index];
			ListViewItem topItem = _listView.TopItem;
			if (listViewItem != null && listViewItem != topItem)
			{
				_listView.EnsureVisible(index);
				_listView.TopItem = listViewItem;
			}
		}
	}
}
