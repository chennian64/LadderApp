#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.ControlsContrib.Common;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class PageSelectionAdapter
{
	private class CutExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly
		{
			get
			{
				if (!_adapter.CopyExecutor.OfflineOnly)
				{
					return _adapter.DeleteExecutor.OfflineOnly;
				}
				return true;
			}
		}

		internal CutExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.CopyExecutor.Can())
			{
				return _adapter.DeleteExecutor.Can();
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			_adapter.CopyExecutor.Do(action);
			_adapter.DeleteExecutor.Do(action);
		}
	}

	private class CopyExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => false;

		internal CopyExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return _adapter.SelectedPageIds.Length != 0;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			PagesClipboardContentCollector pagesClipboardContentCollector = new PagesClipboardContentCollector(_adapter);
			_adapter.Host.ImplementationObject.Accept((ICFCItemVisitor)(object)pagesClipboardContentCollector);
			Clipboard.SetDataObject(_adapter.Host.CreateDataObject(pagesClipboardContentCollector.ItemsToCopy, "CFC_PageSelectionAdapter"), copy: true);
		}
	}

	private class PasteExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal PasteExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return Clipboard.ContainsData("CFC_PageSelectionAdapter");
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0048: Unknown result type (might be due to invalid IL or missing references)
			//IL_0052: Expected O, but got Unknown
			//IL_01ac: Unknown result type (might be due to invalid IL or missing references)
			//IL_01b3: Expected O, but got Unknown
			IDataObject dataObject = Clipboard.GetDataObject();
			ICFCItem[] array = _adapter.Host.ExtractFromDataObject(dataObject, "CFC_PageSelectionAdapter");
			if (array == null)
			{
				return;
			}
			LQueue<ICFCItem> lQueue = new LQueue<ICFCItem>();
			LList<ICFCConnection> lList = new LList<ICFCConnection>();
			ICFCItem[] array2 = array;
			foreach (ICFCItem val in array2)
			{
				if (val is ICFCConnection)
				{
					lList.Add((ICFCConnection)val);
				}
				else
				{
					lQueue.Enqueue(val);
				}
			}
			int num = _adapter.Host.ImplementationObject.Items.Count;
			if (_adapter.Host.SelectedPageIds != null && _adapter.Host.SelectedPageIds.Length == 1)
			{
				int num2 = _adapter.Host.ImplementationObject.Items.IndexOf(_adapter.Host.SelectedPageIds[0]);
				if (num2 >= 0)
				{
					num = num2;
				}
			}
			LDictionary<long, long> lDictionary = new LDictionary<long, long>();
			LList<long> lList2 = new LList<long>();
			while (lQueue.Count > 0)
			{
				ICFCItem obj = lQueue.Dequeue();
				ICFCPage val2 = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
				if (val2 == null)
				{
					continue;
				}
				action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)val2, num++, bAlwaysAssignNewIds: true, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
				lList2.Add(((ICFCItem)val2).Id);
				ICFCItem obj2 = _adapter.Host.ImplementationObject.Find(((ICFCItem)val2).Id);
				ICFCPage val3 = (ICFCPage)(object)((obj2 is ICFCPage) ? obj2 : null);
				Debug.Assert(val3 != null);
				while (lQueue.Count > 0 && lQueue.Peek() is ICFCElement2)
				{
					ICFCElement2 val4 = (ICFCElement2)lQueue.Dequeue();
					long[] array3 = new long[((ICFCElement)val4).Inputs.Count + ((ICFCElement)val4).Outputs.Count];
					for (int j = 0; j < ((ICFCElement)val4).Inputs.Count; j++)
					{
						array3[j] = ((ICFCElement)val4).Inputs[j].Id;
					}
					for (int k = 0; k < ((ICFCElement)val4).Outputs.Count; k++)
					{
						array3[k + ((ICFCElement)val4).Inputs.Count] = ((ICFCElement)val4).Outputs[k].Id;
					}
					action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)val4, num++, bAlwaysAssignNewIds: true, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
					for (int l = 0; l < ((ICFCElement)val4).Inputs.Count; l++)
					{
						if (((ICFCElement)val4).Inputs[l].Id != array3[l])
						{
							lDictionary[array3[l]] = ((ICFCElement)val4).Inputs[l].Id;
						}
					}
					for (int m = 0; m < ((ICFCElement)val4).Outputs.Count; m++)
					{
						if (((ICFCElement)val4).Outputs[m].Id != array3[m + ((ICFCElement)val4).Inputs.Count])
						{
							lDictionary[array3[m + ((ICFCElement)val4).Inputs.Count]] = ((ICFCElement)val4).Outputs[m].Id;
						}
					}
					ICFCItem obj3 = _adapter.Host.ImplementationObject.Find(((ICFCItem)val4).Id);
					ICFCItem obj4 = ((obj3 is ICFCElement2) ? obj3 : null);
					Debug.Assert(obj4 != null);
					((ICFCElement2)obj4).OwningPage = val3;
				}
			}
			foreach (ICFCConnection item in lList)
			{
				long sourcePinId = item.SourcePinId;
				long destinationPinId = item.DestinationPinId;
				long num3 = (lDictionary.ContainsKey(sourcePinId) ? lDictionary[sourcePinId] : sourcePinId);
				long num4 = (lDictionary.ContainsKey(destinationPinId) ? lDictionary[destinationPinId] : destinationPinId);
				ICFCItem obj5 = _adapter.Host.ImplementationObject.Find(num3);
				ICFCPin val5 = (ICFCPin)(object)((obj5 is ICFCPin) ? obj5 : null);
				ICFCItem obj6 = _adapter.Host.ImplementationObject.Find(num4);
				ICFCPin val6 = (ICFCPin)(object)((obj6 is ICFCPin) ? obj6 : null);
				Debug.Assert(val5 != null);
				Debug.Assert(val6 != null);
				item.SourcePin = val5;
				item.DestinationPin = val6;
				action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)item, -1, bAlwaysAssignNewIds: true, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
			}
		}
	}

	private class DeleteExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal DeleteExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return _adapter.SelectedPageIds.Length != 0;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			int num = ((_adapter.ListView.FocusedItem != null) ? _adapter.ListView.FocusedItem.Index : (-1));
			action((IUndoableAction)(object)new RemoveAction(_adapter.Host, _adapter.SelectedPageIds, bAutoRemoveConnectedItems: true));
			if (num >= _adapter.ListView.Items.Count)
			{
				num = _adapter.ListView.Items.Count - 1;
			}
			if (num >= 0)
			{
				_adapter.ListView.Items[num].Selected = true;
				_adapter.ListView.Items[num].Focused = true;
				_adapter.ListView.Items[num].EnsureVisible();
			}
		}
	}

	private class MoveUpExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal MoveUpExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return _adapter.SingleSelectedPageIndex >= 1;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			long pageId = _adapter.SelectedPageIds[0];
			action((IUndoableAction)(object)new MovePageUpAction(_adapter.Host, pageId));
		}
	}

	private class MoveDownExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal MoveDownExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SingleSelectedPageIndex >= 0)
			{
				return _adapter.SingleSelectedPageIndex < _adapter.PageCount - 1;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			long pageId = _adapter.SelectedPageIds[0];
			action((IUndoableAction)(object)new MovePageDownAction(_adapter.Host, pageId));
		}
	}

	private class SendToFrontExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal SendToFrontExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return _adapter.SingleSelectedPageIndex >= 1;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			long pageId = _adapter.SelectedPageIds[0];
			action((IUndoableAction)(object)new SendPageToFrontAction(_adapter.Host, pageId));
		}
	}

	private class SendToBackExecutorImpl : ICommandExecutor
	{
		private PageSelectionAdapter _adapter;

		public bool OfflineOnly => true;

		internal SendToBackExecutorImpl(PageSelectionAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SingleSelectedPageIndex >= 0)
			{
				return _adapter.SingleSelectedPageIndex < _adapter.PageCount - 1;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			long pageId = _adapter.SelectedPageIds[0];
			action((IUndoableAction)(object)new SendPageToBackAction(_adapter.Host, pageId));
		}
	}

	private int _scrollDirection = -1;

	private long[] _cachedSelection;

	private bool _inSelectionChanged;

	private ListViewInsertionMark _listViewInsertionMark;

	private const int WM_VSCROLL = 277;

	private const int SB_LINEUP = 0;

	private const int SB_LINEDOWN = 1;

	internal IHost Host { get; private set; }

	internal ListView ListView { get; private set; }

	internal ListViewInsertionMark ListViewInsertionMark
	{
		get
		{
			if (_listViewInsertionMark == null)
			{
				_listViewInsertionMark = new ListViewInsertionMark(ListView);
			}
			return _listViewInsertionMark;
		}
	}

	internal ICommandExecutor CutExecutor { get; private set; }

	internal ICommandExecutor CopyExecutor { get; private set; }

	internal ICommandExecutor PasteExecutor { get; private set; }

	internal ICommandExecutor DeleteExecutor { get; private set; }

	internal ICommandExecutor MoveUpExecutor { get; private set; }

	internal ICommandExecutor MoveDownExecutor { get; private set; }

	internal ICommandExecutor SendToFrontExecutor { get; private set; }

	internal ICommandExecutor SendToBackExecutor { get; private set; }

	internal bool IsFocused => ListView.ContainsFocus;

	public bool IsInputAssistantEnabled => false;

	internal long[] SelectedPageIds
	{
		get
		{
			if (_cachedSelection == null)
			{
				LHashSet<long> lHashSet = new LHashSet<long>();
				foreach (ListViewItem item in ListView.Items)
				{
					if (item != null && item.Selected)
					{
						lHashSet.Add((long)item.Tag);
					}
				}
				_cachedSelection = new long[lHashSet.Count];
				lHashSet.CopyTo(_cachedSelection);
			}
			return _cachedSelection;
		}
		set
		{
			if (!_inSelectionChanged)
			{
				Select(value, ensureVisible: true);
			}
		}
	}

	internal int[] SelectedPageIndices
	{
		get
		{
			LList<int> lList = new LList<int>();
			foreach (int selectedIndex in ListView.SelectedIndices)
			{
				lList.Add(selectedIndex);
			}
			return lList.ToArray();
		}
		set
		{
			SelectPages(value);
		}
	}

	private int SingleSelectedPageIndex
	{
		get
		{
			if (ListView.SelectedIndices != null && ListView.SelectedIndices.Count == 1)
			{
				return ListView.SelectedIndices[0];
			}
			return -1;
		}
	}

	private int PageCount => ListView.Items.Count;

	[DllImport("user32.dll", CharSet = CharSet.Auto)]
	private static extern int SendMessage(IntPtr hWnd, int wMsg, IntPtr wParam, IntPtr lParam);

	internal PageSelectionAdapter(IHost host, ListView pageSelectionListView)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (pageSelectionListView == null)
		{
			throw new ArgumentNullException("pageSelectionListView");
		}
		Host = host;
		if (Host is CFCEditor)
		{
			((CFCEditor)Host).MessageIndicationController.MessagesModified += OnMessageIndicationControllerMessagesModified;
		}
		ListView = pageSelectionListView;
		ListView.DrawItem += OnDrawItem;
		ListView.DragDrop += OnDragDrop;
		ListView.DragOver += OnDragOver;
		ListView.DragLeave += OnDragLeave;
		ListView.ItemDrag += OnItemDrag;
		ListView.ItemSelectionChanged += OnItemSelectionChanged;
		ListView.MouseUp += OnMouseUp;
		ListView.SizeChanged += OnSizeChanged;
		CutExecutor = new CutExecutorImpl(this);
		CopyExecutor = new CopyExecutorImpl(this);
		PasteExecutor = new PasteExecutorImpl(this);
		DeleteExecutor = new DeleteExecutorImpl(this);
		MoveUpExecutor = new MoveUpExecutorImpl(this);
		MoveDownExecutor = new MoveDownExecutorImpl(this);
		SendToFrontExecutor = new SendToFrontExecutorImpl(this);
		SendToBackExecutor = new SendToBackExecutorImpl(this);
	}

	private void OnMessageIndicationControllerMessagesModified(object sender, EventArgs e)
	{
		ListView.Invalidate();
	}

	internal void Reload()
	{
		int singleSelectedPageIndex = SingleSelectedPageIndex;
		ListView.Items.Clear();
		try
		{
			ListView.BeginUpdate();
			int num = 0;
			foreach (ICFCPage page in Common.GetPages(Host.ImplementationObject))
			{
				InsertItem(num++, page);
			}
		}
		finally
		{
			ListView.EndUpdate();
		}
		if (ListView.Items.Count > 0)
		{
			if (singleSelectedPageIndex >= 0 && singleSelectedPageIndex < ListView.Items.Count)
			{
				ListView.Items[singleSelectedPageIndex].Selected = true;
				ListView.Items[singleSelectedPageIndex].Focused = true;
			}
			else
			{
				ListView.Items[0].Selected = true;
				ListView.Items[0].Focused = true;
			}
		}
	}

	internal void HandleTimer()
	{
		if (_scrollDirection != -1)
		{
			SendMessage(ListView.Handle, 277, (IntPtr)_scrollDirection, IntPtr.Zero);
			_scrollDirection = -1;
		}
	}

	private void OnDragOver(object sender, DragEventArgs e)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Invalid comparison between Unknown and I4
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Invalid comparison between Unknown and I4
		ItemType val = Host.ToolBoxItemFromDataObject(e.Data);
		ICFCItem[] array = Host.ExtractFromDataObject(e.Data, "CFC_PageSelectionAdapter");
		if ((int)val != 2 && (array == null || array.Length == 0))
		{
			e.Effect = DragDropEffects.None;
			ListViewInsertionMark.Index = -1;
			return;
		}
		if ((int)val == 2)
		{
			e.Effect = DragDropEffects.Copy;
		}
		else if (((uint)e.KeyState & 8u) != 0)
		{
			e.Effect = DragDropEffects.Copy;
		}
		else
		{
			e.Effect = DragDropEffects.Move;
		}
		Point pt = ListView.PointToClient(new Point(e.X, e.Y));
		int num = ListViewInsertionMark.NearestIndex(pt);
		if (num >= 0)
		{
			Rectangle itemRect = ListView.GetItemRect(num);
			if (pt.Y > itemRect.Top + itemRect.Height / 2)
			{
				ListViewInsertionMark.AppearsAfterItem = true;
			}
			else
			{
				ListViewInsertionMark.AppearsAfterItem = false;
			}
		}
		ListViewInsertionMark.Index = num;
		if (pt.Y <= ListView.Font.Height)
		{
			_scrollDirection = 0;
		}
		else if (pt.Y >= ListView.ClientSize.Height - ListView.Font.Height)
		{
			_scrollDirection = 1;
		}
		else
		{
			_scrollDirection = -1;
		}
	}

	private void OnDragLeave(object sender, EventArgs e)
	{
		ListViewInsertionMark.Index = -1;
		_scrollDirection = -1;
	}

	private void OnItemDrag(object sender, ItemDragEventArgs e)
	{
		if (!Host.AttemptToModify())
		{
			return;
		}
		long[] selectedPageIds = SelectedPageIds;
		PagesClipboardContentCollector pagesClipboardContentCollector = new PagesClipboardContentCollector(this);
		Host.ImplementationObject.Accept((ICFCItemVisitor)(object)pagesClipboardContentCollector);
		IDataObject data = Host.CreateDataObject(pagesClipboardContentCollector.ItemsToCopy, "CFC_PageSelectionAdapter");
		try
		{
			Host.BeginCompoundAction();
			ListView.Cursor = Cursors.WaitCursor;
			if (ListView.DoDragDrop(data, DragDropEffects.Copy | DragDropEffects.Move) == DragDropEffects.Move)
			{
				Host.PerformAction((IUndoableAction)(object)new RemoveAction(Host, selectedPageIds, bAutoRemoveConnectedItems: true), recordForUndo: true, restoreOldSelection: false);
			}
		}
		finally
		{
			ListView.Cursor = Cursors.Default;
			Host.EndCompoundAction();
		}
	}

	private void OnDragDrop(object sender, DragEventArgs e)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Invalid comparison between Unknown and I4
		//IL_00eb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f5: Expected O, but got Unknown
		//IL_0429: Unknown result type (might be due to invalid IL or missing references)
		//IL_0226: Unknown result type (might be due to invalid IL or missing references)
		//IL_022d: Expected O, but got Unknown
		ItemType val = Host.ToolBoxItemFromDataObject(e.Data);
		ICFCItem[] array = Host.ExtractFromDataObject(e.Data, "CFC_PageSelectionAdapter");
		int num = ListViewInsertionMark.Index;
		if (num < 0 && ListView.Items.Count > 0)
		{
			e.Effect = DragDropEffects.None;
			return;
		}
		if (ListViewInsertionMark.AppearsAfterItem || ListView.Items.Count == 0)
		{
			num++;
		}
		if ((int)val == 2 && Host.AttemptToModify())
		{
			ICFCPage val2 = InsertPage(num);
			Select(new long[1] { ((ICFCItem)val2).Id }, ensureVisible: true);
		}
		else if (array != null && Host.AttemptToModify())
		{
			LQueue<ICFCItem> lQueue = new LQueue<ICFCItem>();
			LList<ICFCConnection> lList = new LList<ICFCConnection>();
			ICFCItem[] array2 = array;
			foreach (ICFCItem val3 in array2)
			{
				if (val3 is ICFCConnection)
				{
					lList.Add((ICFCConnection)val3);
				}
				else
				{
					lQueue.Enqueue(val3);
				}
			}
			int num2 = Host.ImplementationObject.Items.Count;
			if (num < ListView.Items.Count)
			{
				ListViewItem listViewItem = ListView.Items[num];
				int num3 = Host.ImplementationObject.Items.IndexOf((long)listViewItem.Tag);
				if (num3 >= 0)
				{
					num2 = num3;
				}
			}
			LDictionary<long, long> lDictionary = new LDictionary<long, long>();
			LList<long> lList2 = new LList<long>();
			while (lQueue.Count > 0)
			{
				ICFCItem obj = lQueue.Dequeue();
				ICFCPage val4 = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
				if (val4 == null)
				{
					continue;
				}
				Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val4, num2++, bAlwaysAssignNewIds: true, assignPageId: false, Host.RoutingImplementationObject.RoutingPaths), recordForUndo: true, restoreOldSelection: false);
				lList2.Add(((ICFCItem)val4).Id);
				ICFCItem obj2 = Host.ImplementationObject.Find(((ICFCItem)val4).Id);
				ICFCPage val5 = (ICFCPage)(object)((obj2 is ICFCPage) ? obj2 : null);
				Debug.Assert(val5 != null);
				while (lQueue.Count > 0 && lQueue.Peek() is ICFCElement2)
				{
					ICFCElement2 val6 = (ICFCElement2)lQueue.Dequeue();
					long[] array3 = new long[((ICFCElement)val6).Inputs.Count + ((ICFCElement)val6).Outputs.Count];
					for (int j = 0; j < ((ICFCElement)val6).Inputs.Count; j++)
					{
						array3[j] = ((ICFCElement)val6).Inputs[j].Id;
					}
					for (int k = 0; k < ((ICFCElement)val6).Outputs.Count; k++)
					{
						array3[k + ((ICFCElement)val6).Inputs.Count] = ((ICFCElement)val6).Outputs[k].Id;
					}
					Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val6, num2++, bAlwaysAssignNewIds: true, assignPageId: false, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
					for (int l = 0; l < ((ICFCElement)val6).Inputs.Count; l++)
					{
						if (((ICFCElement)val6).Inputs[l].Id != array3[l])
						{
							lDictionary[array3[l]] = ((ICFCElement)val6).Inputs[l].Id;
						}
					}
					for (int m = 0; m < ((ICFCElement)val6).Outputs.Count; m++)
					{
						if (((ICFCElement)val6).Outputs[m].Id != array3[m + ((ICFCElement)val6).Inputs.Count])
						{
							lDictionary[array3[m + ((ICFCElement)val6).Inputs.Count]] = ((ICFCElement)val6).Outputs[m].Id;
						}
					}
					Host.PerformAction((IUndoableAction)(object)new SetOwningPageAction(Host, ((ICFCItem)val6).Id, ((ICFCItem)val5).Id), recordForUndo: true, restoreOldSelection: false);
				}
			}
			foreach (ICFCConnection item in lList)
			{
				((ICFCRoutingImplementationObject)Host.ImplementationObject).RoutingPaths.RemoveConnection(Common.CreateCFCRoutingConnection(((ICFCItem)item).Id, Host));
				long sourcePinId = item.SourcePinId;
				long destinationPinId = item.DestinationPinId;
				long num4 = (lDictionary.ContainsKey(sourcePinId) ? lDictionary[sourcePinId] : sourcePinId);
				long num5 = (lDictionary.ContainsKey(destinationPinId) ? lDictionary[destinationPinId] : destinationPinId);
				ICFCItem obj3 = Host.ImplementationObject.Find(num4);
				ICFCPin val7 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
				ICFCItem obj4 = Host.ImplementationObject.Find(num5);
				ICFCPin val8 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
				Debug.Assert(val7 != null);
				Debug.Assert(val8 != null);
				item.SourcePin = val7;
				item.DestinationPin = val8;
				Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)item, -1, bAlwaysAssignNewIds: true, assignPageId: false, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false, bStructuralChanges: false);
			}
			DeselectAll();
			Select(lList2.ToArray(), ensureVisible: true);
		}
		ListViewInsertionMark.Index = -1;
		_scrollDirection = -1;
		ListView.Focus();
	}

	private ICFCPage InsertPage(int index)
	{
		int nIndex = Host.ImplementationObject.Items.Count;
		Size size = Size.Empty;
		int num = 0;
		foreach (ICFCPage page in Common.GetPages(Host.ImplementationObject))
		{
			size = ((ICFCItem)page).Bounds.Size;
			num = page.MarginWidth;
			if (index-- == 0)
			{
				nIndex = ((ICFCItem)page).OwningList.IndexOf((ICFCItem)(object)page);
				break;
			}
		}
		if (size.Width <= 0)
		{
			size.Width = OptionsHelper.DefaultPageWidth;
		}
		if (size.Height <= 0)
		{
			size.Height = OptionsHelper.DefaultPageHeight;
		}
		if (num <= 0)
		{
			num = OptionsHelper.DefaultMarginWidth;
		}
		ICFCPage val = APEnvironment.CreateCFCPage();
		val.Name.Text = string.Empty;
		val.Description.Text = string.Empty;
		((ICFCItem)val).Bounds = new Rectangle(Point.Empty, size);
		val.MarginWidth = num;
		Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val, nIndex, bAlwaysAssignNewIds: true, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
		return val;
	}

	private void OnDrawItem(object sender, DrawListViewItemEventArgs e)
	{
		//IL_00ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_010d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0123: Unknown result type (might be due to invalid IL or missing references)
		Rectangle itemRect = ListView.GetItemRect(e.ItemIndex, ItemBoundsPortion.ItemOnly);
		itemRect.Width--;
		itemRect.Height--;
		e.Graphics.FillRectangle(Brushes.White, itemRect);
		if (e.Item.Selected)
		{
			Color color = ((!ListView.ContainsFocus) ? SystemColors.Control : ColorHelper.GetVSNetSelectionColor());
			using Brush brush = new SolidBrush(color);
			e.Graphics.FillRectangle(brush, itemRect);
		}
		ICFCItem obj = Host.ImplementationObject.Find((long)e.Item.Tag);
		ICFCPage val = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
		if (val != null && val is ICFCModification && ((ICFCModification)val).IsModified)
		{
			Color color2 = Color.Empty;
			if (((ICFCModification)val).Added)
			{
				color2 = Color.Green;
			}
			else if (((ICFCModification)val).Changed)
			{
				color2 = Color.Red;
			}
			else if (((ICFCModification)val).Deleted)
			{
				color2 = Color.Blue;
			}
			else if (((ICFCModification)val).Accepted)
			{
				color2 = Color.Gold;
			}
			using Pen pen = new Pen(color2, 2.5f);
			e.Graphics.DrawRectangle(pen, new Rectangle(itemRect.Location, new Size(itemRect.Width - 2, itemRect.Height - 3)));
		}
		else if (e.Item.Focused && ListView.ContainsFocus)
		{
			e.Graphics.DrawRectangle(SystemPens.Highlight, itemRect);
		}
		using Font font = new Font(ListView.Font.FontFamily, 2f * ListView.Font.Size, FontStyle.Bold);
		int num = (int)e.Graphics.MeasureString("99", font).Width + 4;
		Rectangle rectangle = new Rectangle(itemRect.X, itemRect.Y, num, itemRect.Height);
		StringFormat stringFormat = new StringFormat();
		stringFormat.LineAlignment = StringAlignment.Center;
		stringFormat.Alignment = StringAlignment.Far;
		stringFormat.Trimming = StringTrimming.EllipsisCharacter;
		stringFormat.FormatFlags = StringFormatFlags.NoWrap;
		string s = $"{e.ItemIndex + 1}";
		e.Graphics.DrawString(s, font, Brushes.DarkGray, rectangle, stringFormat);
		Rectangle rectangle2 = new Rectangle(itemRect.X + num + 4, itemRect.Y, itemRect.Width - num - 4, itemRect.Height);
		StringFormat stringFormat2 = new StringFormat();
		stringFormat2.LineAlignment = StringAlignment.Center;
		stringFormat2.Alignment = StringAlignment.Near;
		stringFormat2.Trimming = StringTrimming.EllipsisCharacter;
		stringFormat2.FormatFlags = StringFormatFlags.NoWrap;
		string empty = string.Empty;
		empty = ((val == null || !(val.Name.Text != e.Item.Text)) ? e.Item.Text : val.Name.Text);
		e.Graphics.DrawString(empty, ListView.Font, Brushes.Black, rectangle2, stringFormat2);
		if (Host is CFCEditor && val != null)
		{
			MessageIndication pageMessage = ((CFCEditor)Host).MessageIndicationController.GetPageMessage(val);
			if (pageMessage != null)
			{
				DrawMessageIndication(e.Graphics, pageMessage, stringFormat2, ListView.Font, empty, rectangle2);
			}
		}
	}

	private void DrawMessageIndication(Graphics g, MessageIndication message, StringFormat format, Font font, string stText, Rectangle bounds)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Invalid comparison between Unknown and I4
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Invalid comparison between Unknown and I4
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Invalid comparison between Unknown and I4
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Invalid comparison between Unknown and I4
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Invalid comparison between Unknown and I4
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Invalid comparison between Unknown and I4
		Rectangle measuredDisplayStringRect = GetMeasuredDisplayStringRect(g, format, font, stText, bounds);
		if (message.Precompile && ((int)message.Severity == 2 || (int)message.Severity == 1))
		{
			Common.DrawWavyMessageIndication(g, Pens.Red, measuredDisplayStringRect);
		}
		else if (!message.Precompile && ((int)message.Severity == 2 || (int)message.Severity == 1))
		{
			Common.DrawLineMessageIndication(g, Pens.Red, measuredDisplayStringRect);
		}
		else if (message.Precompile && (int)message.Severity == 4)
		{
			Common.DrawWavyMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
		}
		else if (!message.Precompile && (int)message.Severity == 4)
		{
			Common.DrawLineMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
		}
	}

	private IEnumerable<string> ChunkUpTo(string str, int maxChunkSize)
	{
		for (int i = 0; i < str.Length; i += maxChunkSize)
		{
			yield return str.Substring(i, Math.Min(maxChunkSize, str.Length - i));
		}
	}

	private Rectangle GetMeasuredDisplayStringRect(Graphics g, StringFormat format, Font font, string stText, Rectangle bounds)
	{
		Rectangle result = Rectangle.Empty;
		StringFormat stringFormat = format.Clone() as StringFormat;
		IEnumerable<string> enumerable = ChunkUpTo(stText, 32);
		int num = 0;
		int num2 = 0;
		foreach (string item in enumerable)
		{
			List<CharacterRange> list = new List<CharacterRange>();
			for (int i = 0; i < item.Length; i++)
			{
				_ = num * 32 + i;
				_ = 0;
				list.Add(new CharacterRange(i, 1));
			}
			stringFormat.SetMeasurableCharacterRanges(list.ToArray());
			Region[] array = g.MeasureCharacterRanges(item, font, bounds, stringFormat);
			for (int j = 0; j < array.Length; j++)
			{
				Rectangle rectangle = Rectangle.Round(array[j].GetBounds(g));
				if (result.IsEmpty)
				{
					result = rectangle;
					continue;
				}
				result.Width += rectangle.Width;
				num2 = rectangle.Width;
			}
			num++;
		}
		if (num > 3)
		{
			result.Width += 3 * num2;
		}
		if (result.IsEmpty)
		{
			return bounds;
		}
		result.Height += 2;
		return result;
	}

	private ListViewItem InsertItem(int index, ICFCPage page)
	{
		ListViewItem listViewItem = new ListViewItem(page.Name.Text, 0);
		listViewItem.ToolTipText = GetToolTipText(page);
		listViewItem.Tag = ((ICFCItem)page).Id;
		ListView.Items.Insert(index, listViewItem);
		return listViewItem;
	}

	private ListViewItem ChangeItem(int index, ICFCPage page)
	{
		ListViewItem listViewItem = ListView.Items[index];
		listViewItem.Text = page.Name.Text;
		listViewItem.ToolTipText = GetToolTipText(page);
		listViewItem.Tag = ((ICFCItem)page).Id;
		OnSizeChanged(this, EventArgs.Empty);
		return listViewItem;
	}

	private static string GetToolTipText(ICFCPage page)
	{
		if (page == null)
		{
			return string.Empty;
		}
		string arg = (string.IsNullOrEmpty(page.Name.Text) ? Strings.NoPageName : page.Name.Text);
		string arg2 = (string.IsNullOrEmpty(page.Description.Text) ? Strings.NoPageDescription : page.Description.Text);
		return $"{arg}\r\n{arg2}";
	}

	private void RemoveItem(int index)
	{
		ListView.Items.RemoveAt(index);
	}

	private int GetPageIndex(ICFCPage page)
	{
		int num = 0;
		foreach (ICFCPage page2 in Common.GetPages(Host.ImplementationObject))
		{
			if (((ICFCItem)page).Id == ((ICFCItem)page2).Id)
			{
				return num;
			}
			num++;
		}
		num = 0;
		foreach (ListViewItem item in ListView.Items)
		{
			if (((ICFCItem)page).Id == (long)item.Tag)
			{
				return num;
			}
			num++;
		}
		return -1;
	}

	internal void HandleItemAdded(CFCItemEventArgs e)
	{
		ICFCItem item = e.Item;
		ICFCPage val = (ICFCPage)(object)((item is ICFCPage) ? item : null);
		if (val != null)
		{
			int pageIndex = GetPageIndex(val);
			if (pageIndex >= 0)
			{
				InsertItem(pageIndex, val);
			}
		}
	}

	internal void HandleItemChanged(CFCItemChangedEventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Expected O, but got Unknown
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Expected O, but got Unknown
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_005c: Expected O, but got Unknown
		ICFCItem val = e.Item;
		while (val != null)
		{
			if (val is ICFCPage)
			{
				int pageIndex = GetPageIndex((ICFCPage)val);
				if (pageIndex >= 0)
				{
					ChangeItem(pageIndex, (ICFCPage)val);
					break;
				}
			}
			else
			{
				if (val.OwningList == null || !(val.OwningList.Owner is ICFCItem))
				{
					break;
				}
				val = (ICFCItem)val.OwningList.Owner;
			}
		}
	}

	internal void HandleItemRemoved(CFCItemEventArgs e)
	{
		ICFCItem item = e.Item;
		ICFCPage val = (ICFCPage)(object)((item is ICFCPage) ? item : null);
		if (val != null)
		{
			int pageIndex = GetPageIndex(val);
			if (pageIndex >= 0)
			{
				RemoveItem(pageIndex);
			}
		}
	}

	internal void HandleCurrentStatementChanged(long currentPositionId)
	{
		Select(currentPositionId, 0);
	}

	internal void GetSelection(out long position, out int length)
	{
		position = -1L;
		length = 0;
		IEnumerator enumerator = ListView.SelectedItems.GetEnumerator();
		try
		{
			if (enumerator.MoveNext())
			{
				long nPositionId = (long)((ListViewItem)enumerator.Current).Tag;
				position = PositionHelper.CombinePosition(nPositionId, 0);
			}
		}
		finally
		{
			IDisposable disposable = enumerator as IDisposable;
			if (disposable != null)
			{
				disposable.Dispose();
			}
		}
	}

	internal void Select(long position, int length)
	{
		Select(new long[1] { position }, ensureVisible: true);
	}

	internal IEnumerable<SourceRange> GetSelection()
	{
		foreach (ListViewItem selectedItem in ListView.SelectedItems)
		{
			long num = (long)selectedItem.Tag;
			yield return new SourceRange(num, 0);
		}
	}

	internal void Select(IEnumerable<SourceRange> selection)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		if (selection == null)
		{
			Select(null, ensureVisible: true);
			return;
		}
		int num = 0;
		foreach (SourceRange item in selection)
		{
			_ = item;
			num++;
		}
		long[] array = new long[num];
		num = 0;
		foreach (SourceRange item2 in selection)
		{
			array[num++] = item2.Position;
		}
		Select(array, ensureVisible: true);
	}

	internal void Select(long[] itemIds, bool ensureVisible)
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005c: Expected O, but got Unknown
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_010b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Expected O, but got Unknown
		//IL_011e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_013b: Unknown result type (might be due to invalid IL or missing references)
		//IL_014f: Unknown result type (might be due to invalid IL or missing references)
		//IL_019c: Unknown result type (might be due to invalid IL or missing references)
		bool flag = false;
		try
		{
			int num = int.MaxValue;
			bool[] array = new bool[ListView.Items.Count];
			if (itemIds != null)
			{
				foreach (long num2 in itemIds)
				{
					ICFCItem val = Host.ImplementationObject.Find(num2);
					ICFCPage val2 = (ICFCPage)((val is ICFCPage) ? ((object)(ICFCPage)val) : ((val is ICFCElement2) ? ((ICFCElement2)val).OwningPage : ((val is ICFCText && val.OwningList != null) ? ((val.OwningList.Owner is ICFCPage) ? ((object)(ICFCPage)val.OwningList.Owner) : ((object)((!(val.OwningList.Owner is ICFCElement2)) ? null : ((ICFCElement2)val.OwningList.Owner).OwningPage))) : ((val is ICFCConnection && ((ICFCConnection)val).SourcePin != null && ((ICFCItem)((ICFCConnection)val).SourcePin).OwningList != null && ((ICFCItem)((ICFCConnection)val).SourcePin).OwningList.Owner is ICFCElement2) ? ((ICFCElement2)((ICFCItem)((ICFCConnection)val).SourcePin).OwningList.Owner).OwningPage : ((!(val is ICFCPin) || val.OwningList == null || val.OwningList.Owner == null || !(val.OwningList.Owner is ICFCElement2)) ? null : ((ICFCElement2)val.OwningList.Owner).OwningPage)))));
					int num3 = ((val2 != null) ? GetPageIndex(val2) : (-1));
					if (num3 >= 0 && num3 < array.Length)
					{
						array[num3] = true;
						num = Math.Min(num, num3);
					}
				}
			}
			bool flag2 = false;
			for (int j = 0; j < array.Length; j++)
			{
				if (array[j])
				{
					flag2 = true;
					break;
				}
			}
			if (flag2)
			{
				for (int k = 0; k < ListView.Items.Count; k++)
				{
					if (ListView.Items[k].Selected != array[k])
					{
						if (!flag)
						{
							ListView.BeginUpdate();
							flag = true;
						}
						ListView.Items[k].Selected = array[k];
					}
				}
			}
			if (num >= 0 && num < ListView.Items.Count)
			{
				if (!ListView.Items[num].Focused)
				{
					ListView.Items[num].Focused = true;
				}
				if (ensureVisible)
				{
					ListView.Items[num].EnsureVisible();
				}
			}
		}
		finally
		{
			if (flag)
			{
				ListView.EndUpdate();
			}
		}
	}

	internal void BeginUpdate()
	{
		ListView.BeginUpdate();
	}

	internal void EndUpdate()
	{
		ListView.EndUpdate();
	}

	internal IInputAssistantCategory[] GetInputAssistantCategories()
	{
		return null;
	}

	internal void InputAssistantCompleted(string text)
	{
	}

	internal void SetVisible(bool visible)
	{
	}

	internal void EnableVisibilityChangedNotification()
	{
	}

	internal void Dispose()
	{
	}

	internal void Save(bool commit)
	{
	}

	internal void HandleCurrentImplementationObjectReplaced(ICFCImplementationObject implObj, bool changed)
	{
	}

	internal void SelectAll()
	{
		LList<long> lList = new LList<long>();
		foreach (ICFCPage page in Common.GetPages(Host.ImplementationObject))
		{
			lList.Add(((ICFCItem)page).Id);
		}
		Select(lList.ToArray(), ensureVisible: false);
	}

	internal void DeselectAll()
	{
		ListView.SelectedItems.Clear();
	}

	internal void AdaptGlobalDisplayMode()
	{
	}

	internal void AdaptOnlineMode()
	{
	}

	private void SelectPages(int[] indices)
	{
		bool flag = false;
		try
		{
			for (int i = 0; i < ListView.Items.Count; i++)
			{
				if (!flag && ((ICollection<int>)indices).Contains(i))
				{
					flag = true;
					ListView.BeginUpdate();
					ListView.SelectedIndices.Clear();
				}
				else if (!flag)
				{
					_cachedSelection = null;
					ListView.SelectedIndices.Clear();
				}
				if (((ICollection<int>)indices).Contains(i))
				{
					ListView.Items[i].Selected = true;
				}
			}
		}
		finally
		{
			if (flag)
			{
				ListView.EndUpdate();
			}
			else
			{
				ListView.Refresh();
			}
		}
	}

	internal void Clear()
	{
		_cachedSelection = null;
	}

	private void OnItemSelectionChanged(object sender, ListViewItemSelectionChangedEventArgs e)
	{
		try
		{
			_inSelectionChanged = true;
			_cachedSelection = null;
			Host.SelectedPageIds = SelectedPageIds;
		}
		finally
		{
			_inSelectionChanged = false;
		}
	}

	private void OnMouseUp(object sender, MouseEventArgs e)
	{
		if (e.Button == MouseButtons.Right)
		{
			((IEngine)APEnvironment.Engine).Frame.DisplayContextMenu(Guid.Empty, (Guid[])null, (ContextMenuFilterCallback)null, (Control)ListView, new Point(e.X, e.Y));
		}
	}

	private void OnSizeChanged(object sender, EventArgs e)
	{
		ListView.Columns[0].Width = ListView.Width - SystemInformation.VerticalScrollBarWidth - 2 * SystemInformation.BorderSize.Width - 3;
	}

	internal string GetInstancePath(long nPosition)
	{
		return string.Empty;
	}

	internal string GetPreselectedType(long nPosition)
	{
		return string.Empty;
	}
}
