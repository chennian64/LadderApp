#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ControlsContrib.CommandBar;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class GfxEdAdapter : ICFCViewModel, IDisposable
{
	private class CutExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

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

		internal CutExecutorImpl(GfxEdAdapter adapter)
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
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => false;

		internal CopyExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return _adapter.SelectedItems.Length != 0;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			CellsClipboardContentCollector cellsClipboardContentCollector = new CellsClipboardContentCollector(_adapter);
			_adapter.Host.GetReducedImplementationObject(includePage: false).Accept((ICFCItemVisitor)(object)cellsClipboardContentCollector);
			Clipboard.SetDataObject(_adapter.Host.CreateDataObject(cellsClipboardContentCollector.ItemsToCopy, "CFC_GfxEdAdapter"), copy: true);
		}
	}

	private class PasteExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal PasteExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return Clipboard.ContainsData("CFC_GfxEdAdapter");
		}

		public bool Is()
		{
			return false;
		}

		private bool IsMarginItem(ICFCItem item)
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0013: Unknown result type (might be due to invalid IL or missing references)
			//IL_0019: Invalid comparison between Unknown and I4
			//IL_001c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0021: Unknown result type (might be due to invalid IL or missing references)
			//IL_0027: Invalid comparison between Unknown and I4
			if (item == null)
			{
				return false;
			}
			if (item is ICFCElement2 && ((int)((ICFCElement2)item).PageArea == 1 || (int)((ICFCElement2)item).PageArea == 2))
			{
				return true;
			}
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
			//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00ae: Invalid comparison between Unknown and I4
			//IL_0072: Unknown result type (might be due to invalid IL or missing references)
			//IL_0077: Unknown result type (might be due to invalid IL or missing references)
			//IL_007d: Invalid comparison between Unknown and I4
			//IL_00d6: Unknown result type (might be due to invalid IL or missing references)
			//IL_00e4: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b5: Unknown result type (might be due to invalid IL or missing references)
			//IL_00ba: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c0: Invalid comparison between Unknown and I4
			//IL_0081: Unknown result type (might be due to invalid IL or missing references)
			//IL_0086: Unknown result type (might be due to invalid IL or missing references)
			//IL_008c: Invalid comparison between Unknown and I4
			//IL_0110: Unknown result type (might be due to invalid IL or missing references)
			//IL_0115: Unknown result type (might be due to invalid IL or missing references)
			//IL_011b: Invalid comparison between Unknown and I4
			//IL_0131: Unknown result type (might be due to invalid IL or missing references)
			//IL_011f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0124: Unknown result type (might be due to invalid IL or missing references)
			//IL_012a: Invalid comparison between Unknown and I4
			//IL_0418: Unknown result type (might be due to invalid IL or missing references)
			//IL_041d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0423: Invalid comparison between Unknown and I4
			//IL_0475: Unknown result type (might be due to invalid IL or missing references)
			//IL_047a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0480: Invalid comparison between Unknown and I4
			//IL_014b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0152: Expected O, but got Unknown
			//IL_06eb: Unknown result type (might be due to invalid IL or missing references)
			//IL_06fb: Unknown result type (might be due to invalid IL or missing references)
			//IL_018f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0792: Unknown result type (might be due to invalid IL or missing references)
			//IL_07a2: Unknown result type (might be due to invalid IL or missing references)
			//IL_07db: Unknown result type (might be due to invalid IL or missing references)
			//IL_07e2: Expected O, but got Unknown
			//IL_07bd: Unknown result type (might be due to invalid IL or missing references)
			//IL_07cd: Unknown result type (might be due to invalid IL or missing references)
			//IL_0998: Unknown result type (might be due to invalid IL or missing references)
			//IL_09a6: Unknown result type (might be due to invalid IL or missing references)
			//IL_01a9: Unknown result type (might be due to invalid IL or missing references)
			//IL_01b0: Expected O, but got Unknown
			//IL_0a34: Unknown result type (might be due to invalid IL or missing references)
			//IL_0a42: Unknown result type (might be due to invalid IL or missing references)
			IDataObject dataObject = Clipboard.GetDataObject();
			ICFCItem[] array = _adapter.Host.ExtractFromDataObject(dataObject, "CFC_GfxEdAdapter");
			bool flag = false;
			if (array == null)
			{
				return;
			}
			LDictionary<long, long> lDictionary = new LDictionary<long, long>();
			LDictionary<string, string> lDictionary2 = new LDictionary<string, string>();
			LList<long> lList = new LList<long>();
			LList<ICFCItem> lList2 = new LList<ICFCItem>();
			ICFCItem[] array2 = array;
			foreach (ICFCItem val in array2)
			{
				if (_adapter.Host.SelectedPageIds != null)
				{
					if (val is ICFCElement2 && ((int)((ICFCElement2)val).PageArea == 1 || (int)((ICFCElement2)val).PageArea == 2))
					{
						flag = true;
					}
				}
				else
				{
					if (val is ICFCElement2 && ((int)((ICFCElement2)val).PageArea == 1 || (int)((ICFCElement2)val).PageArea == 2))
					{
						continue;
					}
					if (val is ICFCConnection)
					{
						bool flag2 = false;
						long sourcePinId = ((ICFCConnection)val).SourcePinId;
						long destinationPinId = ((ICFCConnection)val).DestinationPinId;
						ICFCItem[] array3 = array;
						foreach (ICFCItem val2 in array3)
						{
							if (val2 is ICFCElement2 && ((int)((ICFCElement2)val2).PageArea == 1 || (int)((ICFCElement2)val2).PageArea == 2))
							{
								foreach (ICFCPin item in (IEnumerable)((ICFCElement)val2).Inputs)
								{
									ICFCPin val3 = item;
									if (((ICFCItem)val3).Id == sourcePinId || ((ICFCItem)val3).Id == destinationPinId)
									{
										flag2 = true;
										break;
									}
								}
								foreach (ICFCPin item2 in (IEnumerable)((ICFCElement)val2).Outputs)
								{
									ICFCPin val4 = item2;
									if (((ICFCItem)val4).Id == sourcePinId || ((ICFCItem)val4).Id == destinationPinId)
									{
										flag2 = true;
										break;
									}
								}
							}
							if (flag2)
							{
								break;
							}
						}
						if (flag2)
						{
							continue;
						}
					}
					lList2.Add(val);
				}
			}
			if (lList2.Count > 0)
			{
				array = lList2.ToArray();
			}
			Point point = Point.Empty;
			array2 = array;
			foreach (ICFCItem val5 in array2)
			{
				if (!val5.Bounds.IsEmpty)
				{
					Guid guid = TypeGuidAttribute.FromObject((object)val5).Guid;
					if ((guid == APEnvironment.CFCSinkConnectionMarkTypeGuid || guid == APEnvironment.CFCSourceConnectionMarkTypeGuid) && !IsMarginItem(val5))
					{
						lList.Add(val5.Id);
					}
					if (point == Point.Empty)
					{
						point = val5.Bounds.Location;
						continue;
					}
					point.X = Math.Min(point.X, val5.Bounds.X);
					point.Y = Math.Min(point.Y, val5.Bounds.Y);
				}
			}
			Point point2 = _adapter.PixelToGrid(_adapter.Control.PointToCanvas(new Point(_adapter.GridSize, _adapter.GridSize)));
			if (_adapter.Host.SelectedPageIds != null && _adapter.Host.SelectedPageIds.Length == 1)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(_adapter.Host.SelectedPageIds[0]);
				ICFCItem obj2 = ((obj is ICFCPage) ? obj : null);
				Debug.Assert(obj2 != null);
				int num = ((ICFCPage)obj2).MarginWidth;
				if (num <= 0)
				{
					num = OptionsHelper.DefaultMarginWidth;
				}
				point2.X = Math.Max(num + 1, point2.X);
				point2.Y = Math.Max(3, point2.Y);
			}
			LList<Rectangle> lList3 = new LList<Rectangle>();
			array2 = array;
			foreach (ICFCItem val6 in array2)
			{
				if (flag)
				{
					if (val6 is ICFCElement2 && (int)((ICFCElement2)val6).PageArea == 1)
					{
						val6.Bounds = new Rectangle(1, val6.Bounds.Y, val6.Bounds.Width, val6.Bounds.Height);
					}
					else if (val6 is ICFCElement2 && (int)((ICFCElement2)val6).PageArea == 2)
					{
						val6.Bounds = new Rectangle((_adapter.PageSize.Width - _adapter.PageMarginWidth) / _adapter.GridSize + 1, val6.Bounds.Y, val6.Bounds.Width, val6.Bounds.Height);
					}
				}
				else
				{
					val6.Bounds = new Rectangle(val6.Bounds.X - point.X + point2.X, val6.Bounds.Y - point.Y + point2.Y, val6.Bounds.Width, val6.Bounds.Height);
				}
				while (true)
				{
					CFCCell cFCCell = _adapter.Control.GetCellAt(_adapter.GridToPixel(new Point(val6.Bounds.X, val6.Bounds.Y))) as CFCCell;
					if (cFCCell != null)
					{
						while (cFCCell.Parent is CFCCell)
						{
							cFCCell = cFCCell.Parent as CFCCell;
						}
					}
					ICFCItem val7 = ((cFCCell != null) ? _adapter.Host.ImplementationObject.Find(cFCCell.ItemId) : null);
					if ((val7 == null || !(val6.Bounds.Location == val7.Bounds.Location)) && (!flag || !lList3.Contains(val6.Bounds)))
					{
						break;
					}
					val6.Bounds = new Rectangle(flag ? val6.Bounds.X : (val6.Bounds.X + 1), val6.Bounds.Y + 1, val6.Bounds.Width, val6.Bounds.Height);
				}
				lList3.Add(val6.Bounds);
			}
			array2 = array;
			foreach (ICFCItem val8 in array2)
			{
				Guid guid2 = TypeGuidAttribute.FromObject((object)val8).Guid;
				if (val8 is ICFCElement && guid2 == APEnvironment.CFCSourceConnectionMarkTypeGuid)
				{
					string text = ((ICFCText)((ICFCElement)val8).Texts[0]).Text;
					string uniqueConnectionMarkName = Common.GetUniqueConnectionMarkName(_adapter.Host.ImplementationObject, text, alwaysAppendNumber: false);
					if (text != uniqueConnectionMarkName)
					{
						lDictionary2[text] = uniqueConnectionMarkName;
					}
				}
			}
			array2 = array;
			foreach (ICFCItem val9 in array2)
			{
				if (!(val9 is ICFCElement))
				{
					continue;
				}
				Guid guid3 = TypeGuidAttribute.FromObject((object)val9).Guid;
				if (guid3 == APEnvironment.CFCSourceConnectionMarkTypeGuid || guid3 == APEnvironment.CFCSinkConnectionMarkTypeGuid)
				{
					string text2 = ((ICFCText)((ICFCElement)val9).Texts[0]).Text;
					if (lDictionary2.TryGetValue(text2, out var value))
					{
						((ICFCText)((ICFCElement)val9).Texts[0]).Text = value;
					}
				}
				ICFCElement val10 = (ICFCElement)val9;
				long[] array4 = new long[val10.Inputs.Count + val10.Outputs.Count];
				long id = val9.Id;
				for (int k = 0; k < val10.Inputs.Count; k++)
				{
					array4[k] = val10.Inputs[k].Id;
				}
				for (int l = 0; l < val10.Outputs.Count; l++)
				{
					array4[l + val10.Inputs.Count] = val10.Outputs[l].Id;
				}
				action((IUndoableAction)(object)new TopologicalInsertAction(_adapter.Host, (ICFCItem)(object)val10, alwaysAssignNewIds: true));
				lDictionary[id] = ((ICFCItem)val10).Id;
				for (int m = 0; m < val10.Inputs.Count; m++)
				{
					if (val10.Inputs[m].Id != array4[m])
					{
						lDictionary[array4[m]] = val10.Inputs[m].Id;
					}
				}
				for (int n = 0; n < val10.Outputs.Count; n++)
				{
					if (val10.Outputs[n].Id != array4[n + val10.Inputs.Count])
					{
						lDictionary[array4[n + val10.Inputs.Count]] = val10.Outputs[n].Id;
					}
				}
			}
			array2 = array;
			foreach (ICFCItem val11 in array2)
			{
				if (val11 is ICFCConnection)
				{
					long sourcePinId2 = ((ICFCConnection)val11).SourcePinId;
					long destinationPinId2 = ((ICFCConnection)val11).DestinationPinId;
					long num2 = (lDictionary.ContainsKey(sourcePinId2) ? lDictionary[sourcePinId2] : sourcePinId2);
					long num3 = (lDictionary.ContainsKey(destinationPinId2) ? lDictionary[destinationPinId2] : destinationPinId2);
					ICFCItem obj3 = _adapter.Host.ImplementationObject.Find(num2);
					ICFCPin val12 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
					ICFCItem obj4 = _adapter.Host.ImplementationObject.Find(num3);
					ICFCPin val13 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
					Debug.Assert(val12 != null);
					Debug.Assert(val13 != null);
					((ICFCConnection)val11).SourcePin = val12;
					((ICFCConnection)val11).DestinationPin = val13;
					action((IUndoableAction)(object)new AddAction(_adapter.Host, val11, -1, bAlwaysAssignNewIds: true, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
				}
			}
			if (_adapter.Host.SelectedPageIds == null || flag)
			{
				return;
			}
			for (int num4 = 0; num4 < lList.Count; num4++)
			{
				if (lDictionary.ContainsKey(lList[num4]))
				{
					lList[num4] = lDictionary[lList[num4]];
				}
			}
			Common.RemoveConnectionMarks(action, _adapter.Host, lList);
			foreach (long item3 in lList)
			{
				if (_adapter.Host.ImplementationObject.Find(item3) != null)
				{
					action((IUndoableAction)(object)new RemoveAction(_adapter.Host, new long[1] { item3 }, bAutoRemoveConnectedItems: true));
				}
			}
		}
	}

	private class DeleteExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal DeleteExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
			//IL_010d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0113: Invalid comparison between Unknown and I4
			bool flag = _adapter.SelectedItems.Length != 0 && !_adapter.SelectedGroup.HasValue;
			if (flag)
			{
				long[] selectedItems = _adapter.SelectedItems;
				foreach (long num in selectedItems)
				{
					ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
					if (val != null && val.OwningList != null && val.OwningList.Owner is ICFCElement)
					{
						object owner = val.OwningList.Owner;
						ICFCElement val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
						if (val2.HasEnEno && val2.EnEno)
						{
							if (val is ICFCPin)
							{
								ICFCPin val3 = (ICFCPin)(object)((val is ICFCPin) ? val : null);
								int num2 = -1;
								if ((int)val3.Direction == 0)
								{
									num2 = val2.Inputs.IndexOf((ICFCItem)(object)val3);
									if (num2 > -1)
									{
										ICFCItem obj = val2.Texts[num2];
										flag = !IsEnEnoText((ICFCText)(object)((obj is ICFCText) ? obj : null));
									}
								}
								else if ((int)val3.Direction == 1)
								{
									num2 = val2.Outputs.IndexOf((ICFCItem)(object)val3);
									if (num2 > -1)
									{
										ICFCItem obj2 = val2.Texts[val2.Inputs.Count + num2];
										flag = !IsEnEnoText((ICFCText)(object)((obj2 is ICFCText) ? obj2 : null));
									}
								}
							}
							else if (val is ICFCText)
							{
								flag = !IsEnEnoText((ICFCText)(object)((val is ICFCText) ? val : null));
							}
						}
					}
					if (!flag)
					{
						break;
					}
				}
			}
			return flag;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new RemoveAction(_adapter.Host, _adapter.SelectedItems, bAutoRemoveConnectedItems: true));
		}

		private bool IsEnEnoText(ICFCText text)
		{
			if (text != null)
			{
				if (text.Text.Equals("EN", StringComparison.InvariantCultureIgnoreCase) || text.Text.Equals("ENO", StringComparison.InvariantCultureIgnoreCase))
				{
					return true;
				}
				return false;
			}
			return false;
		}
	}

	private class PrepareBoxForForceExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		private Func<string, bool> _callbackFunc;

		public bool OfflineOnly => true;

		internal PrepareBoxForForceExecutorImpl(GfxEdAdapter adapter, Func<string, bool> callback)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
			_callbackFunc = callback;
		}

		public bool Can()
		{
			return Common.CanPrepareBoxForForce(_adapter);
		}

		public void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new PrepareForceValueAction(_adapter.Host, _adapter.SelectedItems, _callbackFunc));
		}

		public bool Is()
		{
			long[] selectedItems = _adapter.SelectedItems;
			int num = 0;
			if (num < selectedItems.Length)
			{
				long num2 = selectedItems[num];
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num2);
				ICFCItem obj2 = ((obj is ICFCElement6) ? obj : null);
				if (obj2 == null)
				{
					return false;
				}
				return ((ICFCElement6)obj2).Forced;
			}
			return false;
		}
	}

	private class NegateExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal NegateExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (!(val is ICFCPin))
				{
					continue;
				}
				if (val != null && val.OwningList != null && val.OwningList.Owner != null)
				{
					object owner = val.OwningList.Owner;
					Guid guid = TypeGuidAttribute.FromObject((owner is ICFCItem) ? owner : null).Guid;
					if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid || guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
					{
						return false;
					}
				}
				return true;
			}
			return false;
		}

		public bool Is()
		{
			//IL_0039: Unknown result type (might be due to invalid IL or missing references)
			bool result = false;
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (val is ICFCPin)
				{
					if (!((ICFCPin)val).Negated)
					{
						return false;
					}
					result = true;
				}
			}
			return result;
		}

		public void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new NegateAction(_adapter.Host, _adapter.SelectedItems));
		}
	}

	private class ConnectSelectedPinsExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal ConnectSelectedPinsExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_0047: Unknown result type (might be due to invalid IL or missing references)
			//IL_004c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0051: Unknown result type (might be due to invalid IL or missing references)
			//IL_0053: Unknown result type (might be due to invalid IL or missing references)
			//IL_0066: Expected I4, but got Unknown
			int num = 0;
			int num2 = 0;
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num3 in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num3);
				Debug.Assert(val != null);
				if (val is ICFCPin)
				{
					PinDirection direction = ((ICFCPin)val).Direction;
					switch ((int)direction)
					{
					case 0:
					case 2:
						num++;
						break;
					case 1:
						num2++;
						break;
					}
				}
				if (num2 > 1)
				{
					return false;
				}
			}
			if (num2 == 1)
			{
				return num >= 1;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0041: Unknown result type (might be due to invalid IL or missing references)
			//IL_0046: Unknown result type (might be due to invalid IL or missing references)
			//IL_004b: Unknown result type (might be due to invalid IL or missing references)
			//IL_004d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0060: Expected I4, but got Unknown
			//IL_0065: Unknown result type (might be due to invalid IL or missing references)
			//IL_006f: Expected O, but got Unknown
			//IL_007c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0082: Expected O, but got Unknown
			ICFCPin val = null;
			LList<ICFCPin> lList = new LList<ICFCPin>();
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val2 = _adapter.Host.ImplementationObject.Find(num);
				if (val2 is ICFCPin)
				{
					PinDirection direction = ((ICFCPin)val2).Direction;
					switch ((int)direction)
					{
					case 0:
					case 2:
						lList.Add((ICFCPin)val2);
						break;
					case 1:
						Debug.Assert(val == null);
						val = (ICFCPin)val2;
						break;
					}
				}
			}
			Debug.Assert(val != null);
			foreach (ICFCPin item in lList)
			{
				_adapter.EstablishConnection(val, item, action);
			}
		}
	}

	private class ClearPreparedParametersExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal ClearPreparedParametersExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			//IL_0041: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (val is ICFCElement4 && ((ICFCElement4)val).PreparedParameters != null && ((ICFCElement4)val).PreparedParameters.Count > 0)
				{
					return true;
				}
			}
			return false;
		}

		public bool Is()
		{
			return true;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			//IL_0041: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (val is ICFCElement4 && ((ICFCElement4)val).PreparedParameters != null && ((ICFCElement4)val).PreparedParameters.Count > 0)
				{
					action((IUndoableAction)(object)new ClearParametersAction(_adapter.Host, val.Id, bParameters: false, bPreparedParameters: true));
				}
			}
		}
	}

	private class EnEnoExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal EnEnoExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (val is ICFCElement && ((ICFCElement)val).HasEnEno)
				{
					return true;
				}
			}
			return false;
		}

		public bool Is()
		{
			//IL_0039: Unknown result type (might be due to invalid IL or missing references)
			//IL_0047: Unknown result type (might be due to invalid IL or missing references)
			bool result = false;
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				if (val is ICFCElement && ((ICFCElement)val).HasEnEno)
				{
					if (!((ICFCElement)val).EnEno)
					{
						return false;
					}
					result = true;
				}
			}
			return result;
		}

		public void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new EnEnoAction(_adapter.Host, _adapter.SelectedItems));
		}
	}

	private class SetResetRefExecutorImpl : ICommandExecutor<SetResetRef>
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal SetResetRefExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can(SetResetRef data)
		{
			//IL_003d: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				Debug.Assert(val != null);
				if (val is ICFCPin && ((ICFCPin)val).HasSetReset)
				{
					return true;
				}
			}
			return false;
		}

		public bool Is(SetResetRef data)
		{
			//IL_0043: Unknown result type (might be due to invalid IL or missing references)
			//IL_006d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0072: Unknown result type (might be due to invalid IL or missing references)
			//IL_0077: Unknown result type (might be due to invalid IL or missing references)
			//IL_005a: Unknown result type (might be due to invalid IL or missing references)
			//IL_005f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0064: Unknown result type (might be due to invalid IL or missing references)
			bool result = false;
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				Debug.Assert(val != null);
				if (!(val is ICFCPin) || !((ICFCPin)val).HasSetReset)
				{
					continue;
				}
				if (val is ICFCPin2 && ((ICFCPin2)val).SetResetRef == data)
				{
					result = true;
					continue;
				}
				if (((ICFCPin)val).SetReset == (SetReset)data)
				{
					result = true;
					continue;
				}
				return false;
			}
			return result;
		}

		public void Do(SetResetRef data, Action<IUndoableAction> action)
		{
			//IL_0048: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
				ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
				if (val != null && val.HasSetReset)
				{
					action((IUndoableAction)(object)new SetResetRefAction(_adapter.Host, num, data));
				}
			}
		}
	}

	private abstract class AbstractOrderExecutorImpl : ICommandExecutor
	{
		protected GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		protected long SelectedPageId
		{
			get
			{
				if (_adapter.Host.SelectedPageIds == null || _adapter.Host.SelectedPageIds.Length != 1)
				{
					return -1L;
				}
				return _adapter.Host.SelectedPageIds[0];
			}
		}

		protected AbstractOrderExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public abstract bool Can();

		protected bool Can(bool requiresSelection)
		{
			if (!requiresSelection)
			{
				return true;
			}
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				Debug.Assert(val != null);
				if (_adapter.Host.ImplementationObject.GetExecutionOrder(val) >= 0)
				{
					return true;
				}
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public abstract void Do(Action<IUndoableAction> action);
	}

	private class MoveUpExecutorImpl : AbstractOrderExecutorImpl
	{
		internal MoveUpExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: true);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new MoveUpAction(_adapter.Host, _adapter.SelectedItems, base.SelectedPageId));
		}
	}

	private class MoveDownExecutorImpl : AbstractOrderExecutorImpl
	{
		internal MoveDownExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: true);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new MoveDownAction(_adapter.Host, _adapter.SelectedItems, base.SelectedPageId));
		}
	}

	private class SendToFrontExecutorImpl : AbstractOrderExecutorImpl
	{
		internal SendToFrontExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: true);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new SendToFrontAction(_adapter.Host, _adapter.SelectedItems, base.SelectedPageId));
		}
	}

	private class SendToBackExecutorImpl : AbstractOrderExecutorImpl
	{
		internal SendToBackExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: true);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new SendToBackAction(_adapter.Host, _adapter.SelectedItems, base.SelectedPageId));
		}
	}

	private class OrderByDataFlowExecutorImpl : AbstractOrderExecutorImpl
	{
		private class PagePlusIndex
		{
			internal ICFCPage Page { get; private set; }

			internal int Index { get; private set; }

			internal PagePlusIndex(ICFCPage page, int index)
			{
				Page = page;
				Index = index;
			}
		}

		internal OrderByDataFlowExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: false);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			//IL_0021: Unknown result type (might be due to invalid IL or missing references)
			//IL_0027: Expected O, but got Unknown
			//IL_0074: Unknown result type (might be due to invalid IL or missing references)
			//IL_007b: Expected O, but got Unknown
			//IL_0086: Unknown result type (might be due to invalid IL or missing references)
			//IL_0094: Unknown result type (might be due to invalid IL or missing references)
			//IL_019a: Unknown result type (might be due to invalid IL or missing references)
			//IL_01a1: Expected O, but got Unknown
			//IL_01fd: Unknown result type (might be due to invalid IL or missing references)
			//IL_0204: Expected O, but got Unknown
			_adapter.IgnoreItemChangedEvents = true;
			ICFCImplementationObject val = (ICFCImplementationObject)((ICloneable)_adapter.Host.ImplementationObject).Clone();
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_adapter.Host.ImplementationObject).OwnerObject;
			TopologicalSortOfAllElements(action);
			LDictionary<long, long> lDictionary = new LDictionary<long, long>();
			foreach (ICFCItem item in (IEnumerable)_adapter.Host.ImplementationObject.Items)
			{
				ICFCItem val2 = item;
				if (val2 is ICFCConnection)
				{
					ICFCPin sourcePin = ((ICFCConnection)val2).SourcePin;
					ICFCPin destinationPin = ((ICFCConnection)val2).DestinationPin;
					if (sourcePin != null && destinationPin != null)
					{
						lDictionary[((ICFCItem)destinationPin).Id] = ((ICFCItem)sourcePin).Id;
					}
				}
			}
			LList<PagePlusIndex> lList = new LList<PagePlusIndex>();
			for (int num = _adapter.Host.ImplementationObject.Items.Count - 1; num >= 0; num--)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Items[num];
				ICFCPage val3 = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
				if (val3 != null)
				{
					lList.Insert(0, new PagePlusIndex(val3, num));
					action((IUndoableAction)(object)new RemoveAction(_adapter.Host, new long[1] { ((ICFCItem)val3).Id }, bAutoRemoveConnectedItems: false));
				}
			}
			LDictionary<long, int> lDictionary2 = new LDictionary<long, int>();
			int num2 = 0;
			foreach (ICFCItem item2 in (IEnumerable)_adapter.Host.ImplementationObject.Items)
			{
				ICFCItem val4 = item2;
				if (!(val4 is ICFCPage))
				{
					lDictionary2[val4.Id] = -1;
				}
			}
			foreach (ICFCItem item3 in (IEnumerable)_adapter.Host.ImplementationObject.Items)
			{
				ICFCItem val5 = item3;
				if (!(val5 is ICFCPage) && lDictionary2[val5.Id] < 0)
				{
					MakeNetwork(val5, num2, lDictionary2, lDictionary, _adapter.Host.ImplementationObject);
					num2++;
				}
			}
			LList<ICFCItem>[] array = new LList<ICFCItem>[num2];
			for (int i = 0; i < num2; i++)
			{
				array[i] = new LList<ICFCItem>();
				for (int j = 0; j < _adapter.Host.ImplementationObject.Items.Count; j++)
				{
					ICFCItem val6 = _adapter.Host.ImplementationObject.Items[j];
					if (!(val6 is ICFCPage) && lDictionary2[val6.Id] == i)
					{
						action((IUndoableAction)(object)new RemoveAction(_adapter.Host, new long[1] { val6.Id }, bAutoRemoveConnectedItems: false, bKeepConnectionPathsInTable: true));
						array[i].Add(val6);
						j--;
					}
				}
			}
			for (int k = 0; k < num2; k++)
			{
				OrderNetwork(array[k], lDictionary, _adapter.Host.ImplementationObject, val);
			}
			for (int l = 0; l < num2; l++)
			{
				foreach (ICFCItem item4 in array[l])
				{
					action((IUndoableAction)(object)new AddAction(_adapter.Host, item4, -1, bAlwaysAssignNewIds: false, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
				}
			}
			foreach (PagePlusIndex item5 in lList)
			{
				action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)item5.Page, item5.Index, bAlwaysAssignNewIds: false, assignPageId: false, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
			}
			val.Items.Clear();
			val = null;
			_adapter.IgnoreItemChangedEvents = false;
		}

		private void TopologicalSortOfAllElements(Action<IUndoableAction> action)
		{
			LList<ICFCItem> lList = new LList<ICFCItem>();
			for (int num = _adapter.Host.ImplementationObject.Items.Count - 1; num >= 0; num--)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Items[num];
				if (!(val is ICFCPage))
				{
					action((IUndoableAction)(object)new RemoveAction(_adapter.Host, new long[1] { val.Id }, bAutoRemoveConnectedItems: false, bKeepConnectionPathsInTable: true));
					val.OwningList = _adapter.Host.ImplementationObject.Items;
					lList.Add(val);
				}
			}
			foreach (ICFCItem item in lList)
			{
				action((IUndoableAction)(object)new TopologicalInsertAction(_adapter.Host, item, alwaysAssignNewIds: false, useElementPageId: true));
			}
		}

		private static void MakeNetwork(ICFCItem item, int nNetworkNumber, LDictionary<long, int> itemIdToNetworkNumber, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			//IL_002b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0031: Expected O, but got Unknown
			Debug.Assert(item != null);
			Debug.Assert(itemIdToNetworkNumber != null);
			itemIdToNetworkNumber[item.Id] = nNetworkNumber;
			if (!(item is ICFCElement))
			{
				return;
			}
			ICFCElement val = (ICFCElement)item;
			for (int i = 0; i < val.Inputs.Count; i++)
			{
				ICFCElement elementConnectedAtInput = GetElementConnectedAtInput(val, i, inputPinIdsToOutputPinIds, implObj);
				if (elementConnectedAtInput != null && itemIdToNetworkNumber[((ICFCItem)elementConnectedAtInput).Id] < 0)
				{
					MakeNetwork((ICFCItem)(object)elementConnectedAtInput, nNetworkNumber, itemIdToNetworkNumber, inputPinIdsToOutputPinIds, implObj);
				}
			}
			for (int j = 0; j < val.Outputs.Count; j++)
			{
				foreach (ICFCElement item2 in GetElementsConnectedAtOutput(val, j, inputPinIdsToOutputPinIds, implObj))
				{
					if (itemIdToNetworkNumber[((ICFCItem)item2).Id] < 0)
					{
						MakeNetwork((ICFCItem)(object)item2, nNetworkNumber, itemIdToNetworkNumber, inputPinIdsToOutputPinIds, implObj);
					}
				}
			}
		}

		private static void OrderNetwork(LList<ICFCItem> itemList, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObjWork, ICFCImplementationObject implObjBackup)
		{
			Debug.Assert(itemList != null);
			Debug.Assert(implObjWork != null);
			Debug.Assert(implObjBackup != null);
			LDictionary<long, bool[]> lDictionary = new LDictionary<long, bool[]>();
			LList<ICFCItem> lList = new LList<ICFCItem>();
			foreach (ICFCItem item2 in itemList)
			{
				FindFeedbacks(item2, lDictionary, inputPinIdsToOutputPinIds, implObjBackup);
			}
			for (int i = 0; i < itemList.Count; i++)
			{
				ICFCItem val = itemList[i];
				if (!(TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSelectorElementTypeGuid) && implObjBackup.GetExecutionOrder(val) < 0)
				{
					itemList.RemoveAt(i);
					lList.Add(val);
					i--;
				}
			}
			for (int j = 0; j < itemList.Count; j++)
			{
				ICFCItem obj = itemList[j];
				ICFCElement val2 = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				if (val2 == null)
				{
					continue;
				}
				bool flag = false;
				for (int k = 0; k < val2.Inputs.Count; k++)
				{
					if (GetElementConnectedAtInput(val2, k, inputPinIdsToOutputPinIds, implObjBackup) != null)
					{
						flag = true;
						break;
					}
				}
				if (!flag)
				{
					itemList.RemoveAt(j);
					lList.Add((ICFCItem)(object)val2);
					j--;
				}
			}
			bool flag2 = false;
			while (itemList.Count > 0 && !flag2)
			{
				flag2 = true;
				for (int l = 0; l < itemList.Count; l++)
				{
					ICFCItem obj2 = itemList[l];
					ICFCElement val3 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
					if (val3 == null)
					{
						continue;
					}
					bool flag3 = false;
					for (int m = 0; m < val3.Outputs.Count; m++)
					{
						if (IsElementConnectedAtOutput(val3, m, inputPinIdsToOutputPinIds, implObjBackup))
						{
							flag3 = true;
							break;
						}
					}
					if (flag3)
					{
						continue;
					}
					bool flag4 = true;
					for (int n = 0; n < val3.Inputs.Count; n++)
					{
						ICFCElement elementConnectedAtInput = GetElementConnectedAtInput(val3, n, inputPinIdsToOutputPinIds, implObjBackup);
						if (elementConnectedAtInput != null && lList.IndexOf((ICFCItem)(object)elementConnectedAtInput) < 0)
						{
							flag4 = false;
							break;
						}
					}
					if (flag4)
					{
						flag2 = false;
						itemList.RemoveAt(l);
						lList.Add((ICFCItem)(object)val3);
						l--;
						break;
					}
				}
				if (!flag2)
				{
					continue;
				}
				for (int num = 0; num < itemList.Count; num++)
				{
					ICFCItem obj3 = itemList[num];
					ICFCElement val4 = (ICFCElement)(object)((obj3 is ICFCElement) ? obj3 : null);
					if (val4 == null)
					{
						continue;
					}
					bool flag5 = false;
					for (int num2 = 0; num2 < val4.Outputs.Count; num2++)
					{
						if (IsElementConnectedAtOutput(val4, num2, inputPinIdsToOutputPinIds, implObjBackup))
						{
							flag5 = true;
							break;
						}
					}
					if (!flag5)
					{
						continue;
					}
					bool flag6 = true;
					for (int num3 = 0; num3 < val4.Inputs.Count; num3++)
					{
						bool[] array = lDictionary[((ICFCItem)val4).Id];
						if (array == null || !array[num3])
						{
							ICFCElement elementConnectedAtInput2 = GetElementConnectedAtInput(val4, num3, inputPinIdsToOutputPinIds, implObjBackup);
							if (elementConnectedAtInput2 != null && lList.IndexOf((ICFCItem)(object)elementConnectedAtInput2) < 0)
							{
								flag6 = false;
							}
						}
					}
					if (flag6)
					{
						flag2 = false;
						itemList.RemoveAt(num);
						lList.Add((ICFCItem)(object)val4);
						num--;
						break;
					}
				}
			}
			while (itemList.Count > 0)
			{
				ICFCItem item = itemList[0];
				itemList.RemoveAt(0);
				lList.Add(item);
			}
			Debug.Assert(itemList.Count == 0);
			foreach (ICFCItem item3 in lList)
			{
				itemList.Add(item3);
			}
		}

		private static ICFCElement GetElementConnectedAtInput(ICFCElement element, int nInput, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			//IL_00b9: Unknown result type (might be due to invalid IL or missing references)
			Debug.Assert(element != null);
			Debug.Assert(nInput >= 0);
			Debug.Assert(nInput < element.Inputs.Count);
			Debug.Assert(inputPinIdsToOutputPinIds != null);
			Debug.Assert(implObj != null);
			ICFCItem obj = element.Inputs[nInput];
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val == null)
			{
				return null;
			}
			if (!inputPinIdsToOutputPinIds.TryGetValue(((ICFCItem)val).Id, out var value))
			{
				return null;
			}
			ICFCItem obj2 = implObj.Find(value);
			ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
			if (val2 == null || ((ICFCItem)val2).OwningList == null)
			{
				return null;
			}
			if (TypeGuidAttribute.FromObject(((ICFCItem)val2).OwningList.Owner).Guid == Common.GUID_CFCSINKCONNECTIONMARK)
			{
				object owner = ((ICFCItem)val2).OwningList.Owner;
				string text = ((ICFCText)((ICFCElement)((owner is ICFCElement) ? owner : null)).Texts[0]).Text;
				bool ambiguous;
				return GetElementConnectedAtInput(Common.GetSourceConnectionMark(implObj, text, null, out ambiguous), 0, inputPinIdsToOutputPinIds, implObj);
			}
			object owner2 = ((ICFCItem)val2).OwningList.Owner;
			return (ICFCElement)((owner2 is ICFCElement) ? owner2 : null);
		}

		private static IEnumerable<ICFCElement> GetElementsConnectedAtOutput(ICFCElement element, int nOutput, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c7: Expected O, but got Unknown
			Debug.Assert(element != null);
			Debug.Assert(nOutput >= 0);
			Debug.Assert(nOutput < element.Outputs.Count);
			Debug.Assert(inputPinIdsToOutputPinIds != null);
			Debug.Assert(implObj != null);
			LList<ICFCElement> lList = new LList<ICFCElement>();
			ICFCItem obj = element.Outputs[nOutput];
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val != null)
			{
				foreach (KeyValuePair<long, long> inputPinIdsToOutputPinId in inputPinIdsToOutputPinIds)
				{
					long key = inputPinIdsToOutputPinId.Key;
					if (inputPinIdsToOutputPinId.Value == ((ICFCItem)val).Id)
					{
						ICFCItem obj2 = implObj.Find(key);
						ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
						if (val2 != null && ((ICFCItem)val2).OwningList != null && ((ICFCItem)val2).OwningList.Owner is ICFCElement)
						{
							lList.Add((ICFCElement)((ICFCItem)val2).OwningList.Owner);
						}
					}
				}
			}
			return lList;
		}

		private static bool IsElementConnectedAtOutput(ICFCElement element, int output, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			Debug.Assert(element != null);
			Debug.Assert(output >= 0);
			Debug.Assert(output < element.Outputs.Count);
			Debug.Assert(inputPinIdsToOutputPinIds != null);
			Debug.Assert(implObj != null);
			ICFCItem obj = element.Outputs[output];
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val != null)
			{
				foreach (KeyValuePair<long, long> inputPinIdsToOutputPinId in inputPinIdsToOutputPinIds)
				{
					if (inputPinIdsToOutputPinId.Value == ((ICFCItem)val).Id)
					{
						ICFCItem obj2 = implObj.Find(inputPinIdsToOutputPinId.Key);
						ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
						if (val2 != null && ((ICFCItem)val2).OwningList != null && ((ICFCItem)val2).OwningList.Owner is ICFCElement)
						{
							return true;
						}
					}
				}
			}
			return false;
		}

		private static void FindFeedbacks(ICFCItem item, LDictionary<long, bool[]> itemIdsToFeedbacks, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			Debug.Assert(item != null);
			Debug.Assert(itemIdsToFeedbacks != null);
			ICFCElement val = (ICFCElement)(object)((item is ICFCElement) ? item : null);
			if (val == null)
			{
				return;
			}
			bool[] array = new bool[val.Inputs.Count];
			itemIdsToFeedbacks[((ICFCItem)val).Id] = array;
			for (int i = 0; i < val.Inputs.Count; i++)
			{
				LHashSet<long> itemIdsAlreadyInUse = new LHashSet<long>();
				ICFCElement elementConnectedAtInput = GetElementConnectedAtInput(val, i, inputPinIdsToOutputPinIds, implObj);
				if (elementConnectedAtInput != null && HasFeedback(elementConnectedAtInput, val, itemIdsAlreadyInUse, itemIdsToFeedbacks, inputPinIdsToOutputPinIds, implObj))
				{
					array[i] = true;
				}
			}
		}

		private static bool HasFeedback(ICFCElement elementThis, ICFCElement elementThat, LHashSet<long> itemIdsAlreadyInUse, LDictionary<long, bool[]> itemIdsToFeedbacks, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
		{
			Debug.Assert(elementThis != null);
			Debug.Assert(elementThat != null);
			Debug.Assert(itemIdsAlreadyInUse != null);
			Debug.Assert(itemIdsToFeedbacks != null);
			if (itemIdsAlreadyInUse.Contains(((ICFCItem)elementThis).Id))
			{
				return false;
			}
			itemIdsAlreadyInUse.Add(((ICFCItem)elementThis).Id);
			if (((ICFCItem)elementThis).Id == ((ICFCItem)elementThat).Id)
			{
				return true;
			}
			for (int i = 0; i < elementThis.Inputs.Count; i++)
			{
				itemIdsToFeedbacks.TryGetValue(((ICFCItem)elementThis).Id, out var value);
				if (value == null || !value[i])
				{
					ICFCElement elementConnectedAtInput = GetElementConnectedAtInput(elementThis, i, inputPinIdsToOutputPinIds, implObj);
					if (elementConnectedAtInput != null && HasFeedback(elementConnectedAtInput, elementThat, itemIdsAlreadyInUse, itemIdsToFeedbacks, inputPinIdsToOutputPinIds, implObj))
					{
						return true;
					}
				}
			}
			return false;
		}
	}

	private class OrderByTopologyExecutorImpl : AbstractOrderExecutorImpl
	{
		internal OrderByTopologyExecutorImpl(GfxEdAdapter adapter)
			: base(adapter)
		{
		}

		public override bool Can()
		{
			return Can(requiresSelection: true);
		}

		public override void Do(Action<IUndoableAction> action)
		{
			_adapter.IgnoreItemChangedEvents = true;
			LList<ICFCItem> lList = new LList<ICFCItem>();
			for (int num = _adapter.Host.ImplementationObject.Items.Count - 1; num >= 0; num--)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Items[num];
				GfxCell cellForItem = _adapter.GetCellForItem(val.Id);
				if (cellForItem != null && cellForItem.Selected)
				{
					action((IUndoableAction)(object)new RemoveAction(_adapter.Host, new long[1] { val.Id }, bAutoRemoveConnectedItems: false, bKeepConnectionPathsInTable: true));
					lList.Add(val);
				}
			}
			foreach (ICFCItem item in lList)
			{
				action((IUndoableAction)(object)new TopologicalInsertAction(_adapter.Host, item, alwaysAssignNewIds: false));
			}
			_adapter.IgnoreItemChangedEvents = false;
		}
	}

	private class SetExecutionOrderExecutorImpl : ICommandExecutor<int>
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		private long SelectedPageId
		{
			get
			{
				if (_adapter.Host.SelectedPageIds == null || _adapter.Host.SelectedPageIds.Length != 1)
				{
					return -1L;
				}
				return _adapter.Host.SelectedPageIds[0];
			}
		}

		internal SetExecutionOrderExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can(int data)
		{
			if (_adapter.SelectedItems.Length != 1)
			{
				return false;
			}
			ICFCItem val = _adapter.Host.ImplementationObject.Find(_adapter.SelectedItems[0]);
			Debug.Assert(val != null);
			return _adapter.Host.ImplementationObject.GetExecutionOrder(val) >= 0;
		}

		public bool Is(int data)
		{
			return false;
		}

		public void Do(int data, Action<IUndoableAction> action)
		{
			action((IUndoableAction)(object)new SetExecutionOrderAction(_adapter.Host, _adapter.SelectedItems[0], data, SelectedPageId));
		}
	}

	private class EditParametersExecutorImpl : IParameterCommandExecutor, ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		private Lazy<IList<ICFCParamaterViewFactory>> _factories = new Lazy<IList<ICFCParamaterViewFactory>>(() => new List<ICFCParamaterViewFactory>(APEnvironment.CFCParamaterViewFactories));

		private CFCParameterPresenter _currentPresenter;

		public bool OfflineOnly => false;

		public ICFCParameterPresenter Presenter => (ICFCParameterPresenter)(object)_currentPresenter;

		internal EditParametersExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_0045: Unknown result type (might be due to invalid IL or missing references)
			//IL_0052: Unknown result type (might be due to invalid IL or missing references)
			if (_adapter.SelectedItems.Length == 1)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(_adapter.SelectedItems[0]);
				Debug.Assert(val != null);
				if (val is ICFCElement && ((ICFCElement)val).Parameters != null)
				{
					return ((ICFCElement)val).Parameters.Count > 0;
				}
				return false;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			Debug.Assert(_adapter.SelectedItems.Length == 1);
			ICFCItem obj = _adapter.Host.ImplementationObject.Find(_adapter.SelectedItems[0]);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			Debug.Assert(val != null);
			if (val != null)
			{
				_adapter.HandleInstanceTextChanged(((ICFCItem)val).Id);
				val = (ICFCElement)(object)Common.GetElementFromObject(_adapter.Host, ((ICFCItem)val).Id);
			}
			if (val == null)
			{
				throw new NullReferenceException("element");
			}
			if (_currentPresenter != null && _currentPresenter.ViewClosed)
			{
				_currentPresenter.Dispose();
				_currentPresenter = null;
			}
			if (_currentPresenter != null)
			{
				return;
			}
			ICFCParameterView val2 = null;
			foreach (ICFCParamaterViewFactory item in _factories.Value)
			{
				if (item.AccecptsObject(_adapter.Host.GetType()))
				{
					val2 = item.Create();
					break;
				}
			}
			if (val2 == null)
			{
				val2 = (ICFCParameterView)(object)new EditParametersDialog();
			}
			CFCParameterPresenter cFCParameterPresenter = (_currentPresenter = new CFCParameterPresenter(val2, val, _adapter));
			val2.Initialize((ICFCParameterPresenter)(object)cFCParameterPresenter);
			cFCParameterPresenter.InitializeView();
			val2.Execute();
		}
	}

	private class EditWorkingSheetExecutorImpl : ICommandExecutor<object[]>
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal EditWorkingSheetExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can(object[] data)
		{
			return _adapter.Host.ImplementationObject is ICFCImplementationObject2;
		}

		public bool Is(object[] data)
		{
			return false;
		}

		public void Do(object[] data, Action<IUndoableAction> action)
		{
			bool flag = (bool)data[0];
			Size size = (Size)data[1];
			Point point = (Point)data[2];
			_adapter.Control.AutoUpdateCanvasSize = flag;
			if (!flag)
			{
				_adapter.Control.CanvasSize = _adapter.GridToPixel(size);
			}
			if (point != Point.Empty)
			{
				_adapter.SelectAll();
				action((IUndoableAction)(object)new MoveAction(_adapter.Host, _adapter.SelectedItems, point));
				_adapter.DeselectAll();
			}
		}
	}

	private class EditPageSizeExecutorImpl : ICommandExecutor<int[]>
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal EditPageSizeExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can(int[] data)
		{
			return _adapter.Host.SelectedPageIds != null;
		}

		public bool Is(int[] data)
		{
			return false;
		}

		public void Do(int[] data, Action<IUndoableAction> action)
		{
			//IL_014d: Unknown result type (might be due to invalid IL or missing references)
			_adapter.GetCurrentPageSize(out var pageSize, out var marginWidth);
			Size size = new Size(data[0], data[1]);
			int num = data[2];
			foreach (ICFCPage page in Common.GetPages(_adapter.Host.ImplementationObject))
			{
				action((IUndoableAction)(object)new SetPageAttributesAction(_adapter.Host, ((ICFCItem)page).Id, size, num));
			}
			Point offset = new Point(marginWidth - num + size.Width - pageSize.Width, 0);
			CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
			{
				//IL_000b: Unknown result type (might be due to invalid IL or missing references)
				//IL_0011: Invalid comparison between Unknown and I4
				ICFCElement2 val = (ICFCElement2)(object)((item is ICFCElement2) ? item : null);
				return val != null && (int)val.PageArea == 2;
			});
			_adapter.Host.ImplementationObject.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
			long[] itemIds = Array.ConvertAll(new LList<ICFCItem>(collectItemsVisitor.Result).ToArray(), (ICFCItem item) => item.Id);
			action((IUndoableAction)(object)new MoveAction(_adapter.Host, itemIds, offset));
			if (_adapter.Host.ImplementationObject is ICFCRoutingImplementationObject)
			{
				((ICFCRoutingImplementationObject)_adapter.Host.ImplementationObject).RoutingPaths.Clear();
			}
			_adapter.InvalidateAll();
			_adapter.Validate();
		}
	}

	private class ResetPinsExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal ResetPinsExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SelectedItems.Length != 0)
			{
				long[] selectedItems = _adapter.SelectedItems;
				foreach (long num in selectedItems)
				{
					ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
					Debug.Assert(obj != null);
					Guid guid = TypeGuidAttribute.FromObject((object)obj).Guid;
					if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid)
					{
						return true;
					}
				}
				return false;
			}
			return true;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_0037: Invalid comparison between Unknown and I4
			//IL_005f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0065: Expected O, but got Unknown
			long[] selectedItems = _adapter.SelectedItems;
			if (_adapter.SelectedItems.Length == 0)
			{
				string resetPinsForMultipleItems = Strings.ResetPinsForMultipleItems;
				if ((int)APEnvironment.MessageService.Prompt(resetPinsForMultipleItems, (PromptChoice)2, (PromptResult)2, "CFCEditorPromptToResetPinsForMultipleItems", (object[])null) != 2)
				{
					return;
				}
				foreach (ICFCItem item in (IEnumerable)_adapter.Host.ImplementationObject.Items)
				{
					ICFCItem val = item;
					Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
					if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid)
					{
						_adapter.Select(val.Id, bEnsureVisible: true);
					}
				}
			}
			long[] selectedItems2 = _adapter.SelectedItems;
			foreach (long num in selectedItems2)
			{
				ICFCItem val2 = _adapter.Host.ImplementationObject.Find(num);
				if (val2 != null)
				{
					Guid guid2 = TypeGuidAttribute.FromObject((object)val2).Guid;
					if (guid2 == APEnvironment.CFCBoxElementTypeGuid)
					{
						_adapter.HandleBoxTypeChanged(val2.Id, bResetPins: true);
					}
					else if (guid2 == APEnvironment.CFCComposerElementTypeGuid)
					{
						_adapter.HandleComposerTypeChanged(val2.Id);
					}
					else if (guid2 == APEnvironment.CFCSelectorElementTypeGuid)
					{
						_adapter.HandleSelectorTypeChanged(val2.Id);
					}
				}
			}
			_adapter.Select(selectedItems, bEnsureVisible: true);
		}
	}

	private class RemoveUnusedPinsExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal RemoveUnusedPinsExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SelectedItems.Length != 0)
			{
				long[] selectedItems = _adapter.SelectedItems;
				foreach (long num in selectedItems)
				{
					ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
					Debug.Assert(obj != null);
					Guid guid = TypeGuidAttribute.FromObject((object)obj).Guid;
					if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid)
					{
						return true;
					}
				}
				return false;
			}
			return true;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_0037: Invalid comparison between Unknown and I4
			//IL_012d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0132: Unknown result type (might be due to invalid IL or missing references)
			//IL_0137: Unknown result type (might be due to invalid IL or missing references)
			//IL_0139: Unknown result type (might be due to invalid IL or missing references)
			//IL_013c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0162: Expected I4, but got Unknown
			//IL_005f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0065: Expected O, but got Unknown
			//IL_01d9: Unknown result type (might be due to invalid IL or missing references)
			//IL_01e3: Expected O, but got Unknown
			//IL_025c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0266: Expected O, but got Unknown
			long[] selectedItems = _adapter.SelectedItems;
			if (_adapter.SelectedItems.Length == 0)
			{
				string removeUnusedPinsForMultipleItems = Strings.RemoveUnusedPinsForMultipleItems;
				if ((int)APEnvironment.MessageService.Prompt(removeUnusedPinsForMultipleItems, (PromptChoice)2, (PromptResult)2, "CFCEditorPrompToRemoveUnusedPinsForMultipleItems", (object[])null) != 2)
				{
					return;
				}
				foreach (ICFCItem item in (IEnumerable)_adapter.Host.ImplementationObject.Items)
				{
					ICFCItem val = item;
					Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
					if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid)
					{
						_adapter.Select(val.Id, bEnsureVisible: true);
					}
				}
			}
			long[] selectedItems2 = _adapter.SelectedItems;
			foreach (long num in selectedItems2)
			{
				ICFCItem val2 = _adapter.Host.ImplementationObject.Find(num);
				if (val2 == null)
				{
					continue;
				}
				bool flag = false;
				bool flag2 = false;
				Guid guid2 = TypeGuidAttribute.FromObject((object)val2).Guid;
				if (guid2 == APEnvironment.CFCBoxElementTypeGuid)
				{
					KindOfCall kindOfCall = ((ICFCElement)val2).KindOfCall;
					switch (kindOfCall - 1)
					{
					case 0:
					case 1:
					case 2:
					case 4:
					case 5:
						flag = true;
						flag2 = true;
						break;
					case 3:
					case 7:
						flag2 = true;
						break;
					}
				}
				else if (guid2 == APEnvironment.CFCComposerElementTypeGuid)
				{
					flag = true;
				}
				else if (guid2 == APEnvironment.CFCSelectorElementTypeGuid)
				{
					flag2 = true;
				}
				ICFCElement val3 = (ICFCElement)(object)((val2 is ICFCElement) ? val2 : null);
				if (val3 == null)
				{
					continue;
				}
				if (flag)
				{
					for (int num2 = val3.Inputs.Count - 1; num2 >= (val3.EnEno ? 1 : 0); num2--)
					{
						if (!Common.IsConnected(_adapter.Host.ImplementationObject, (ICFCPin)val3.Inputs[num2]))
						{
							if (val3.Inputs.Count - 1 < val3.MinInputPinCount)
							{
								break;
							}
							_adapter.RemoveInputFromComplexElement(((ICFCItem)val3).Id, num2, bRecordForUndo: true);
						}
					}
				}
				if (!flag2)
				{
					continue;
				}
				for (int num3 = val3.Outputs.Count - 1; num3 >= (val3.EnEno ? 1 : 0); num3--)
				{
					if (!Common.IsConnected(_adapter.Host.ImplementationObject, (ICFCPin)val3.Outputs[num3]))
					{
						if (val3.Outputs.Count - 1 < val3.MinOutputPinCount)
						{
							break;
						}
						_adapter.RemoveOutputFromComplexElement(((ICFCItem)val3).Id, num3, bRecordForUndo: true);
					}
				}
			}
			_adapter.Select(selectedItems, bEnsureVisible: true);
		}
	}

	private class ConnectionMarkExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal ConnectionMarkExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			//IL_0064: Unknown result type (might be due to invalid IL or missing references)
			//IL_006e: Expected O, but got Unknown
			if (_adapter.Host.SelectedPageIds != null)
			{
				return false;
			}
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				Debug.Assert(val != null);
				if (val is ICFCPin)
				{
					IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(_adapter.Host.ImplementationObject, (ICFCPin)val);
					if (associatedConnections != null && associatedConnections.Count > 0)
					{
						return true;
					}
				}
				else if (val is ICFCElement)
				{
					if (TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
					{
						return true;
					}
					if (TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
					{
						return true;
					}
				}
			}
			return false;
		}

		public bool Is()
		{
			//IL_0053: Unknown result type (might be due to invalid IL or missing references)
			//IL_005d: Expected O, but got Unknown
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = _adapter.Host.ImplementationObject.Find(num);
				Debug.Assert(val != null);
				if (val is ICFCPin)
				{
					IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(_adapter.Host.ImplementationObject, (ICFCPin)val);
					if (associatedConnections == null)
					{
						continue;
					}
					foreach (ICFCConnection item in associatedConnections)
					{
						object owner = ((ICFCItem)item.SourcePin).OwningList.Owner;
						ICFCElement val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
						object owner2 = ((ICFCItem)item.DestinationPin).OwningList.Owner;
						ICFCElement val3 = (ICFCElement)((owner2 is ICFCElement) ? owner2 : null);
						if ((val2 != null && TypeGuidAttribute.FromObject((object)val2).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid) || (val3 != null && TypeGuidAttribute.FromObject((object)val3).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid))
						{
							return true;
						}
					}
				}
				else if (val is ICFCElement)
				{
					if (TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
					{
						return true;
					}
					if (TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
					{
						return true;
					}
				}
			}
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			if (Is())
			{
				RemoveConnectionMarks(action);
			}
			else
			{
				AddConnectionMarks(action);
			}
		}

		private void AddConnectionMarks(Action<IUndoableAction> action)
		{
			//IL_0042: Unknown result type (might be due to invalid IL or missing references)
			//IL_0048: Invalid comparison between Unknown and I4
			//IL_0075: Unknown result type (might be due to invalid IL or missing references)
			//IL_0086: Unknown result type (might be due to invalid IL or missing references)
			//IL_029b: Unknown result type (might be due to invalid IL or missing references)
			//IL_00f4: Unknown result type (might be due to invalid IL or missing references)
			//IL_0102: Unknown result type (might be due to invalid IL or missing references)
			long[] selectedItems = _adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
				ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
				if (val == null)
				{
					continue;
				}
				Guid? groupId = null;
				ICFCPin val2;
				IList<ICFCConnection> associatedConnections;
				if ((int)val.Direction == 1)
				{
					val2 = val;
					object owner = ((ICFCItem)val2).OwningList.Owner;
					ICFCElement val3 = (ICFCElement)((owner is ICFCElement) ? owner : null);
					if (val3 != null && val3 is ICFCItem5 && ((ICFCItem5)val3).IsPartOfAGroup)
					{
						groupId = ((ICFCItem5)val3).ElementGroupId;
					}
				}
				else
				{
					val2 = null;
					associatedConnections = Common.GetAssociatedConnections(_adapter.Host.ImplementationObject, val);
					if (associatedConnections != null)
					{
						foreach (ICFCConnection item in associatedConnections)
						{
							object owner2 = ((ICFCItem)item.SourcePin).OwningList.Owner;
							ICFCElement val4 = (ICFCElement)((owner2 is ICFCElement) ? owner2 : null);
							if (val4 != null && val4 is ICFCItem5 && ((ICFCItem5)val4).IsPartOfAGroup)
							{
								groupId = ((ICFCItem5)val4).ElementGroupId;
							}
							if (val4 != null && TypeGuidAttribute.FromObject((object)val4).Guid != APEnvironment.CFCSinkConnectionMarkTypeGuid)
							{
								val2 = item.SourcePin;
							}
						}
					}
				}
				if (val2 == null)
				{
					continue;
				}
				ICFCElement val5 = null;
				ICFCConnection val6 = null;
				LList<ICFCPin> lList = new LList<ICFCPin>();
				associatedConnections = Common.GetAssociatedConnections(_adapter.Host.ImplementationObject, val2);
				if (associatedConnections != null)
				{
					foreach (ICFCConnection item2 in associatedConnections)
					{
						object owner3 = ((ICFCItem)item2.DestinationPin).OwningList.Owner;
						ICFCElement val7 = (ICFCElement)((owner3 is ICFCElement) ? owner3 : null);
						if (val7 != null)
						{
							if (TypeGuidAttribute.FromObject((object)val7).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
							{
								val5 = val7;
								val6 = item2;
							}
							else
							{
								lList.Add(item2.DestinationPin);
							}
						}
					}
				}
				if (lList.Count == 0)
				{
					continue;
				}
				if (associatedConnections != null)
				{
					LList<long> lList2 = new LList<long>();
					foreach (ICFCConnection item3 in associatedConnections)
					{
						if (val6 != item3)
						{
							lList2.Add(((ICFCItem)item3).Id);
						}
					}
					action((IUndoableAction)(object)new RemoveAction(_adapter.Host, lList2.ToArray(), bAutoRemoveConnectedItems: false));
				}
				string name;
				if (val5 != null)
				{
					Debug.Assert(val5.Texts != null);
					Debug.Assert(val5.Texts.Count > 0);
					name = ((ICFCText)val5.Texts[0]).Text;
				}
				else
				{
					name = null;
					val5 = CreateSourceConnectionMarkAtPin(val2, action, ref name, groupId);
				}
				if (name == null || val5 == null)
				{
					continue;
				}
				foreach (ICFCPin item4 in lList)
				{
					object owner4 = ((ICFCItem)item4).OwningList.Owner;
					ICFCItem5 val8 = (ICFCItem5)((owner4 is ICFCItem5) ? owner4 : null);
					CreateSinkConnectionMarkAtPin(item4, action, name, (val8 != null) ? val8.ElementGroupId : null);
				}
			}
		}

		private void RemoveConnectionMarks(Action<IUndoableAction> action)
		{
			Common.RemoveConnectionMarks(action, _adapter.Host, _adapter.SelectedItems);
		}

		private ICFCElement CreateSourceConnectionMarkAtPin(ICFCPin pin, Action<IUndoableAction> action, ref string name, Guid? groupId)
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Invalid comparison between Unknown and I4
			//IL_0132: Unknown result type (might be due to invalid IL or missing references)
			Debug.Assert(pin != null);
			Debug.Assert((int)pin.Direction == 1);
			GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)pin).Id);
			Debug.Assert(cellForItem != null);
			Point pointCanvas = new Point(cellForItem.AbsoluteBounds.Right + 2 * _adapter.GridSize, cellForItem.AbsoluteBounds.Top);
			Point pointControl = _adapter.Control.PointToControl(pointCanvas);
			ICFCText primaryText;
			long? num = _adapter.InsertNewObject((ItemType)14, pointControl, out primaryText);
			ICFCElement val = null;
			if (num.HasValue)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num.Value);
				val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				Debug.Assert(val != null);
				Debug.Assert(val.Inputs.Count == 1);
				ICFCItem obj2 = val.Inputs[0];
				ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
				Debug.Assert(val2 != null);
				ICFCConnection val3 = APEnvironment.CreateCFCConnection();
				Debug.Assert(val3 != null);
				val3.SourcePin = pin;
				val3.DestinationPin = val2;
				if (val is ICFCItem5 && groupId.HasValue)
				{
					((ICFCItem5)val).ElementGroupId = groupId.Value;
				}
				action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)val3, -1, bAlwaysAssignNewIds: false, assignPageId: true, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
			}
			if (name != null && primaryText != null)
			{
				action((IUndoableAction)(object)new ChangeTextAction(_adapter.Host, ((ICFCItem)primaryText).Id, name, bNewModifiable: true));
			}
			if (name == null && primaryText != null)
			{
				name = primaryText.Text;
			}
			return val;
		}

		private ICFCElement CreateSinkConnectionMarkAtPin(ICFCPin pin, Action<IUndoableAction> action, string name, Guid? groupId)
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Invalid comparison between Unknown and I4
			//IL_0135: Unknown result type (might be due to invalid IL or missing references)
			Debug.Assert(pin != null);
			Debug.Assert((int)pin.Direction != 1);
			GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)pin).Id);
			Debug.Assert(cellForItem != null);
			Point pointCanvas = new Point(cellForItem.AbsoluteBounds.Left - 3 * _adapter.GridSize, cellForItem.AbsoluteBounds.Top);
			Point pointControl = _adapter.Control.PointToControl(pointCanvas);
			ICFCText primaryText;
			long? num = _adapter.InsertNewObject((ItemType)15, pointControl, out primaryText);
			ICFCElement val = null;
			if (num.HasValue)
			{
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num.Value);
				val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				Debug.Assert(val != null);
				Debug.Assert(val.Outputs.Count == 1);
				ICFCItem obj2 = val.Outputs[0];
				ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
				Debug.Assert(val2 != null);
				ICFCConnection val3 = APEnvironment.CreateCFCConnection();
				Debug.Assert(val3 != null);
				val3.SourcePin = val2;
				val3.DestinationPin = pin;
				if (val is ICFCItem5 && groupId.HasValue)
				{
					((ICFCItem5)val).ElementGroupId = groupId.Value;
				}
				action((IUndoableAction)(object)new AddAction(_adapter.Host, (ICFCItem)(object)val3, -1, bAlwaysAssignNewIds: false, assignPageId: true, (_adapter.Host.RoutingImplementationObject != null) ? _adapter.Host.RoutingImplementationObject.RoutingPaths : null));
			}
			if (primaryText != null)
			{
				action((IUndoableAction)(object)new ChangeTextAction(_adapter.Host, ((ICFCItem)primaryText).Id, name, bNewModifiable: true));
			}
			if (val != null)
			{
				using Graphics graphics = _adapter.Control.CreateGraphics();
				int num2 = (int)graphics.MeasureString(name, _adapter.Control.Font).Width + _adapter.GridSize;
				num2 /= _adapter.GridSize;
				action((IUndoableAction)(object)new MoveAction(_adapter.Host, new long[1] { ((ICFCItem)val).Id }, new Point(-num2, 0)));
			}
			return val;
		}
	}

	private class SelectConnectedPinsExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => false;

		internal SelectConnectedPinsExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SelectedItems.Length != 1)
			{
				return false;
			}
			ICFCItem obj = _adapter.Host.ImplementationObject.Find(_adapter.SelectedItems[0]);
			bool flag = obj is ICFCPin;
			bool flag2 = false;
			Guid guid = TypeGuidAttribute.FromObject((object)obj).Guid;
			if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid || guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
			{
				flag2 = true;
			}
			return flag || flag2;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_0048: Unknown result type (might be due to invalid IL or missing references)
			//IL_004d: Unknown result type (might be due to invalid IL or missing references)
			//IL_004e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0060: Expected I4, but got Unknown
			if (_adapter.SelectedItems.Length != 1)
			{
				return;
			}
			ICFCItem val = _adapter.Host.ImplementationObject.Find(_adapter.SelectedItems[0]);
			if (val is ICFCPin)
			{
				ICFCPin val2 = (ICFCPin)(object)((val is ICFCPin) ? val : null);
				if (val2 != null)
				{
					PinDirection direction = val2.Direction;
					switch ((int)direction)
					{
					case 0:
					case 2:
						_adapter.SelectConnectedOutputPins();
						break;
					case 1:
						_adapter.SelectConnectedInputPins();
						break;
					}
				}
			}
			else
			{
				Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
				if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
				{
					_adapter.SelectConnectedInputPinsSourceConnectionMark();
				}
				else if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
				{
					_adapter.SelectConnectedOutputPinSinkConnectionMark();
				}
			}
		}
	}

	private class AddInputPinToComplexElementExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal AddInputPinToComplexElementExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SelectedItems == null)
			{
				return false;
			}
			if (_adapter.SelectedItems.Length == 1)
			{
				long num = _adapter.SelectedItems[0];
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
				ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				if (val != null && val.Inputs.Count + 1 <= val.MaxInputPinCount)
				{
					return true;
				}
				return false;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00ae: Invalid comparison between Unknown and I4
			ICFCElement val = null;
			long num = ((!_adapter.AddPinToComplexElementId.HasValue) ? _adapter.SelectedItems[0] : _adapter.AddPinToComplexElementId.Value);
			ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
			val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			try
			{
				if (val != null)
				{
					action((IUndoableAction)(object)new AddPinToComplexElementAction(_adapter.Host, ((ICFCItem)val).Id, val.Inputs.Count, (PinDirection)0));
					ICFCItem obj2 = _adapter.Host.ImplementationObject.Find(num);
					val = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
					if ((int)val.KindOfCall == 1)
					{
						_adapter.ChangeInputTextOfComplexElement(((ICFCItem)val).Id, val.Inputs.Count - 1, string.Empty, bModifiable: false, bRecordForUndo: true);
					}
					else
					{
						_adapter.ChangeInputTextOfComplexElement(((ICFCItem)val).Id, val.Inputs.Count - 1, "???", bModifiable: true, bRecordForUndo: true);
					}
				}
			}
			finally
			{
				_adapter.AddPinToComplexElementId = null;
			}
		}
	}

	private class AddOutputPinToComplexElementExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal AddOutputPinToComplexElementExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			if (_adapter.SelectedItems == null)
			{
				return false;
			}
			if (_adapter.SelectedItems.Length == 1)
			{
				long num = _adapter.SelectedItems[0];
				ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
				ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				if (val != null && val.Outputs.Count + 1 <= val.MaxOutputPinCount)
				{
					return true;
				}
				return false;
			}
			return false;
		}

		public bool Is()
		{
			return false;
		}

		public void Do(Action<IUndoableAction> action)
		{
			//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00ae: Invalid comparison between Unknown and I4
			ICFCElement val = null;
			long num = ((!_adapter.AddPinToComplexElementId.HasValue) ? _adapter.SelectedItems[0] : _adapter.AddPinToComplexElementId.Value);
			ICFCItem obj = _adapter.Host.ImplementationObject.Find(num);
			val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			if (val != null)
			{
				action((IUndoableAction)(object)new AddPinToComplexElementAction(_adapter.Host, ((ICFCItem)val).Id, val.Outputs.Count, (PinDirection)1));
				ICFCItem obj2 = _adapter.Host.ImplementationObject.Find(num);
				val = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
				if ((int)val.KindOfCall == 1)
				{
					_adapter.ChangeOutputTextOfComplexElement(((ICFCItem)val).Id, val.Outputs.Count - 1, string.Empty, bModifiable: false, bRecordForUndo: true);
				}
				else
				{
					_adapter.ChangeOutputTextOfComplexElement(((ICFCItem)val).Id, val.Outputs.Count - 1, "???", bModifiable: true, bRecordForUndo: true);
				}
			}
		}
	}

	private class IncurPreparedParametersExecutorImpl : ICommandExecutor
	{
		private GfxEdAdapter _adapter;

		public bool OfflineOnly => true;

		internal IncurPreparedParametersExecutorImpl(GfxEdAdapter adapter)
		{
			if (adapter == null)
			{
				throw new ArgumentNullException("adapter");
			}
			_adapter = adapter;
		}

		public bool Can()
		{
			return CFCPreparedParameterHandler.Instance.PreparedValuesPending;
		}

		public bool Is()
		{
			return true;
		}

		public void Do(Action<IUndoableAction> action)
		{
			LList<ICFCParameter> preparedParameters = new LList<ICFCParameter>((IEnumerable<ICFCParameter>)_adapter.Host.ParameterImplementationObject.ParameterManager.GetAllParameters((ParameterOrigin)1));
			action((IUndoableAction)(object)new IncurPreparedParametersAction(_adapter.Host, preparedParameters));
		}
	}

	private LDictionary<long, IGfxCell> _cells = new LDictionary<long, IGfxCell>();

	private int _cachedGridSize = -1;

	private long[] _cachedSelection;

	private RoutingTable _routingTable;

	private Rectangle _dragLimitRect;

	private bool _duringValidate;

	private int _updateCount;

	private LHashSet<long> _invalidItems = new LHashSet<long>();

	private LHashSet<long> _invalidConnections = new LHashSet<long>();

	private bool _allItemsAreInvalid;

	private Rectangle _lastVisibleCanvas;

	private ToolTip _toolTip;

	private Rectangle _toolTipRectangle = Rectangle.Empty;

	private Point _currentMousePosition = Point.Empty;

	private Point _currentHoverPosition = Point.Empty;

	private bool _windowInFront;

	private bool _hovered;

	private long _hoverStartTicks;

	private bool _visible;

	private bool _visibilityChangeNotificationEnabled;

	private Size _pageSize;

	private int _pageMarginWidth;

	private CommandBarContextMenu _routingContextMenu;

	private ICFCLineSegment _lineSegment;

	private Point _mousePosition;

	private long[] _collisionIds;

	private static int _nCollisionIndex = 0;

	private bool _bPaintRubberline;

	private Guid? _nSelectedGroup;

	private LDictionary<TypeClass, Color> _lineColors;

	private Hashtable _connectionColorTable;

	private DateTime? _scrollTime;

	private bool _bRefreshColors;

	private ICFCRoutingImplementationObject _printImpl;

	private bool _bShowGridPoints;

	private bool _bAdviseUserDialogShownDuringValidate;

	private long? _nAddPinToComplexElementId;

	private bool _bFontChangedHandled;

	private readonly Font _cfcDefaultFont = new Font(FontFamily.GenericSansSerif, 8.25f);

	private bool _bDuringSelectionChanged;

	private bool _bDuringSelectAll;

	private LHashSet<long> _selectedUnroutableConnnections = new LHashSet<long>();

	private LDictionary<long, long> _forceValueCache = new LDictionary<long, long>();

	private static IHost s_dndSourceHost;

	private static Guid s_dndBeginDragObjectGuid;

	private static Guid s_dndEndDragObjectGuid;

	private static bool s_dndSnapToX;

	private static bool s_inOrOutputInMargin;

	private static readonly TimeSpan MAXIMUM_COMPLEX_ROUTING_TIMESPAN = new TimeSpan(10000000L);

	private static readonly TimeSpan MAXIMUM_SINGLE_CONNECTION_ROUTING_TIMESPAN = new TimeSpan(1000000L);

	private static readonly TimeSpan MINIMUM_SUBSEQUENT_SIMPLISTIC_ROUTING_TIMESPAN = new TimeSpan(5000000L);

	private static readonly TimeSpan MAXIMUM_ADVANCED_ROUTING_TIMESPAN = new TimeSpan(50000000L);

	private static readonly TimeSpan INFINITE_TIMESPAN = new TimeSpan(long.MaxValue);

	private static readonly TimeSpan COLOR_TABLE_RECREATION_TIMESPAN = new TimeSpan(10000000L);

	internal IRefactoringUpdatePinsContext RefactoringUpdatePinsContext { get; set; }

	internal bool IgnoreItemChangedEvents { get; set; }

	internal IDictionary<long, long> ForcedValueCache => _forceValueCache;

	public IEnumerable<IGfxCell> Cells
	{
		get
		{
			Stack<IGfxCell> stack = new Stack<IGfxCell>();
			for (int num = Host.ImplementationObject.Items.Count - 1; num >= 0; num--)
			{
				ICFCItem val = Host.ImplementationObject.Items[num];
				IGfxCell val2 = (IGfxCell)((val != null) ? /*isinst with value type is only supported in some contexts*/: null);
				if (val2 != null)
				{
					stack.Push(val2);
				}
			}
			while (stack.Count > 0)
			{
				IGfxCell cell = stack.Pop();
				yield return cell;
				if (cell.Cells == null)
				{
					continue;
				}
				foreach (IGfxCell item in cell.Cells.Reverse())
				{
					stack.Push(item);
				}
			}
		}
	}

	public bool ShowBoxIcon { get; private set; }

	internal IHost Host { get; private set; }

	internal CFCGfxEdControl Control { get; private set; }

	internal bool PaintRoutingButton { get; set; }

	internal bool ReadOnly { get; set; }

	internal bool PrintMode { get; private set; }

	internal ICommandExecutor CutExecutor { get; private set; }

	internal ICommandExecutor CopyExecutor { get; private set; }

	internal ICommandExecutor PasteExecutor { get; private set; }

	internal ICommandExecutor DeleteExecutor { get; private set; }

	internal ICommandExecutor NegateExecutor { get; private set; }

	internal ICommandExecutor ConnectSelectedPinsExecutor { get; private set; }

	internal ICommandExecutor EnEnoExecutor { get; private set; }

	internal ICommandExecutor<SetResetRef> SetResetRefExecutor { get; private set; }

	internal ICommandExecutor MoveUpExecutor { get; private set; }

	internal ICommandExecutor MoveDownExecutor { get; private set; }

	internal ICommandExecutor SendToFrontExecutor { get; private set; }

	internal ICommandExecutor SendToBackExecutor { get; private set; }

	internal ICommandExecutor OrderByDataFlowExecutor { get; private set; }

	internal ICommandExecutor OrderByTopologyExecutor { get; private set; }

	internal ICommandExecutor<object[]> EditWorkingSheetExecutor { get; private set; }

	internal ICommandExecutor<int[]> EditPageSizeExecutor { get; private set; }

	internal ICommandExecutor<int> SetExecutionOrderExecutor { get; private set; }

	internal IParameterCommandExecutor EditParametersExecutor { get; private set; }

	internal ICommandExecutor ResetPinsExecutor { get; private set; }

	internal ICommandExecutor RemoveUnusedPinsExecutor { get; private set; }

	internal ICommandExecutor ConnectionMarkExecutor { get; private set; }

	internal ICommandExecutor SelectConnectedPinsExecutor { get; private set; }

	internal ICommandExecutor AddInputPinToComplexElementExecutor { get; private set; }

	internal ICommandExecutor AddOutputPinToComplexElementExecutor { get; private set; }

	internal ICommandExecutor IncurPreparedParametersExecutor { get; private set; }

	internal ICommandExecutor ClearPreparedParametersExecutor { get; private set; }

	internal ICommandExecutor PrepareBoxForForceExecutor { get; private set; }

	internal InlineMonitoring InlineMonitoring { get; private set; }

	internal long CurrentPositionId { get; private set; }

	public RoutingTable RoutingTable => _routingTable;

	public Point MousePositionOnUp => _mousePosition;

	internal int PageMarginWidth => _pageMarginWidth;

	internal Size PageSize => _pageSize;

	public int GridSize
	{
		get
		{
			if (_cachedGridSize < 0)
			{
				using Graphics graphics = Control.CreateGraphics();
				if (PrintMode)
				{
					graphics.PageUnit = GraphicsUnit.Millimeter;
					graphics.PageScale = 0.1f;
				}
				Font font = ((!(Attrs.Font.Name == _cfcDefaultFont.Name) || Attrs.Font.Size != _cfcDefaultFont.Size) ? Attrs.Font : Control.Font);
				_cachedGridSize = graphics.MeasureString("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_", font).ToSize().Height + 2;
			}
			return _cachedGridSize;
		}
	}

	internal long? AddPinToComplexElementId
	{
		get
		{
			return _nAddPinToComplexElementId;
		}
		set
		{
			_nAddPinToComplexElementId = value;
		}
	}

	public long[] SelectedItems
	{
		get
		{
			if (_cachedSelection == null)
			{
				LList<long> lList = new LList<long>();
				foreach (long key in _cells.Keys)
				{
					if (GetCellForItem(key).Selected)
					{
						lList.Add(key);
					}
				}
				_cachedSelection = lList.ToArray();
				if (_cachedSelection != null)
				{
					Array.Sort(_cachedSelection);
				}
			}
			return _cachedSelection;
		}
	}

	internal Rectangle ExplicitRoutingButtonBounds
	{
		get
		{
			Rectangle result = new Rectangle(Control.Width - 23, 3, 20, 20);
			if (Control.VerticalScroll.Visible)
			{
				result.Offset(-SystemInformation.VerticalScrollBarWidth, 0);
			}
			return result;
		}
	}

	IEnumerable<IInputAssistantCategory> ICFCViewModel.InputAssistantCategories => GetInputAssistantCategories();

	public bool IsInputAssistantEnabled
	{
		get
		{
			if (SelectedItems == null || SelectedItems.Length != 1 || InlineMonitoring != null)
			{
				return false;
			}
			long nItemId = SelectedItems[0];
			if (GetCellForItem(nItemId) is CFCCell cFCCell)
			{
				return cFCCell.InputAssistantCategories != null;
			}
			return false;
		}
	}

	internal TimeSpan MaximumComplexRoutingTimespan => MAXIMUM_COMPLEX_ROUTING_TIMESPAN;

	internal TimeSpan MaximumSingleConnectionRoutingTimespan => MAXIMUM_SINGLE_CONNECTION_ROUTING_TIMESPAN;

	public Guid? SelectedGroup
	{
		get
		{
			return _nSelectedGroup;
		}
		set
		{
			_nSelectedGroup = value;
		}
	}

	internal ICFCRoutingImplementationObject PrintImplementationObject
	{
		set
		{
			_printImpl = value;
		}
	}

	public ICFCConnectionPathTable ConnectionPathTable => Host.RoutingImplementationObject.RoutingPaths;

	public event EventHandler<CFCRoutingEventArgs> RoutingDone;

	public GfxEdAdapter(IHost host, GfxEdControl control, bool bPrintMode, bool bPaintRoutingButton, bool readOnly)
	{
		//IL_0281: Unknown result type (might be due to invalid IL or missing references)
		//IL_028b: Expected O, but got Unknown
		//IL_0422: Unknown result type (might be due to invalid IL or missing references)
		//IL_042c: Expected O, but got Unknown
		//IL_0438: Unknown result type (might be due to invalid IL or missing references)
		//IL_0442: Expected O, but got Unknown
		//IL_044e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0458: Expected O, but got Unknown
		//IL_0464: Unknown result type (might be due to invalid IL or missing references)
		//IL_046e: Expected O, but got Unknown
		//IL_0481: Unknown result type (might be due to invalid IL or missing references)
		//IL_048b: Expected O, but got Unknown
		//IL_0497: Unknown result type (might be due to invalid IL or missing references)
		//IL_04a1: Expected O, but got Unknown
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		Host = host;
		Control = (CFCGfxEdControl)control;
		Control.AdditionalPaint += OnAdditionalPaint;
		Control.AdditionalPaintBelow += OnAdditionalPaintBelow;
		Control.SelectionChanged += OnSelectionChanged;
		Control.MouseDown += OnMouseDown;
		Control.MouseUp += OnMouseUp;
		Control.MouseMove += OnMouseMove;
		Control.MouseLeave += OnMouseLeave;
		Control.KeyDown += OnKeyDown;
		Control.KeyPress += OnKeyPress;
		Control.DragDrop += OnDragDrop;
		Control.NeighborCellHandler = MyNeighborCellHandler;
		Control.DragEnter += OnDragEnter;
		Control.DragOver += OnDragOver;
		Control.Scroll += OnScroll;
		Control.SizeChanged += OnSizeChanged;
		Control.PaintOverlay += OnPaintOverlay;
		Control.DoubleClick += OnDoubleClick;
		Control.Scroll += OnControlScroll;
		Control.ZoomFactorChanged += OnControlZoomFactorChanged;
		Control.MouseWheel += OnControlMouseWheel;
		APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
		Attrs.AttributsChanged += OnAttributsChanged;
		PrintMode = bPrintMode;
		PaintRoutingButton = bPaintRoutingButton;
		ReadOnly = readOnly;
		CutExecutor = new CutExecutorImpl(this);
		CopyExecutor = new CopyExecutorImpl(this);
		PasteExecutor = new PasteExecutorImpl(this);
		DeleteExecutor = new DeleteExecutorImpl(this);
		NegateExecutor = new NegateExecutorImpl(this);
		ConnectSelectedPinsExecutor = new ConnectSelectedPinsExecutorImpl(this);
		EnEnoExecutor = new EnEnoExecutorImpl(this);
		SetResetRefExecutor = new SetResetRefExecutorImpl(this);
		MoveUpExecutor = new MoveUpExecutorImpl(this);
		MoveDownExecutor = new MoveDownExecutorImpl(this);
		SendToFrontExecutor = new SendToFrontExecutorImpl(this);
		SendToBackExecutor = new SendToBackExecutorImpl(this);
		OrderByDataFlowExecutor = new OrderByDataFlowExecutorImpl(this);
		OrderByTopologyExecutor = new OrderByTopologyExecutorImpl(this);
		EditWorkingSheetExecutor = new EditWorkingSheetExecutorImpl(this);
		EditPageSizeExecutor = new EditPageSizeExecutorImpl(this);
		SetExecutionOrderExecutor = new SetExecutionOrderExecutorImpl(this);
		EditParametersExecutor = new EditParametersExecutorImpl(this);
		ResetPinsExecutor = new ResetPinsExecutorImpl(this);
		RemoveUnusedPinsExecutor = new RemoveUnusedPinsExecutorImpl(this);
		ConnectionMarkExecutor = new ConnectionMarkExecutorImpl(this);
		SelectConnectedPinsExecutor = new SelectConnectedPinsExecutorImpl(this);
		AddInputPinToComplexElementExecutor = new AddInputPinToComplexElementExecutorImpl(this);
		AddOutputPinToComplexElementExecutor = new AddOutputPinToComplexElementExecutorImpl(this);
		IncurPreparedParametersExecutor = new IncurPreparedParametersExecutorImpl(this);
		ClearPreparedParametersExecutor = new ClearPreparedParametersExecutorImpl(this);
		PrepareBoxForForceExecutor = new PrepareBoxForForceExecutorImpl(this, PromptReflectionAttributeDetected);
		_toolTip = new ToolTip();
		CurrentPositionId = -1L;
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureChanged += new SignatureChangedEventHandler(OnLMMSignatureChanged);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureInserted += new SignatureChangedEventHandler(OnLMMSignatureChanged);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureDeleted += new SignatureChangedEventHandler(OnLMMSignatureChanged);
		((IObjectManager6)APEnvironment.ObjectMgr).ProjectLoadFinished += new ProjectLoadFinishedEventHandler(OnObjectMgrProjectLoadFinished);
		if (APEnvironment.BPMgrOrNull != null)
		{
			((IBPManager)APEnvironment.BPMgrOrNull).BreakpointSet += new BPEventHandler(OnBreakpointSet);
			((IBPManager)APEnvironment.BPMgrOrNull).BreakpointCleared += new BPEventHandler(OnBreakpointSet);
		}
		_lineColors = OptionsHelper.LineColors;
		ShowBoxIcon = OptionsHelper.ShowBoxIcon;
		UpdateOptions();
	}

	private bool PromptReflectionAttributeDetected(string stType)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Invalid comparison between Unknown and I4
		return (int)APEnvironment.MessageService.Prompt(string.Format(Strings.Error_SignatureContainsReflectionAttribute, stType), (PromptChoice)2, (PromptResult)2, "PrompRefectionBroken", new object[0]) == 2;
	}

	private void OnBreakpointSet(object sender, BPEventArgs e)
	{
		UpdateBreakpoints(e.Breakpoint);
	}

	internal void UpdateBreakpoints(IBP breakpoint)
	{
		if (breakpoint.ProjectHandle == Host.ProjectHandle && breakpoint.ObjectGuid == Host.ObjectGuid)
		{
			IBP obj = ((breakpoint is IBP4) ? breakpoint : null);
			if (obj != null && ((IBP2)obj).Watchpoint)
			{
				AdaptOnlineMode();
			}
		}
	}

	private void RebuildForcedValueCache()
	{
		//IL_00ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f2: Invalid comparison between Unknown and I4
		//IL_0111: Unknown result type (might be due to invalid IL or missing references)
		//IL_0118: Expected O, but got Unknown
		_forceValueCache.Clear();
		try
		{
			if (!APEnvironment.ObjectMgr.ExistsProject(Host.ProjectHandle) || !((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(Host.ProjectHandle, Host.ObjectGuid))
			{
				return;
			}
			Guid applicationGuid = Common.GetApplicationGuid(Host.ProjectHandle, Host.ObjectGuid);
			IBPManager7 bPMgrOrNull = APEnvironment.BPMgrOrNull;
			IBP[] array = ((bPMgrOrNull != null) ? bPMgrOrNull.GetBreakpoints(applicationGuid, Host.ProjectHandle, Host.ObjectGuid) : null) ?? null;
			if (array == null)
			{
				return;
			}
			IBP[] array2 = array;
			foreach (IBP obj in array2)
			{
				IBP4 val = (IBP4)(object)((obj is IBP4) ? obj : null);
				if (string.IsNullOrEmpty((val != null) ? val.CodeToExecute : null))
				{
					continue;
				}
				ICFCItem obj2 = Host.ImplementationObject.Find(((IBP)val).Position);
				ICFCElement val2 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
				if (val2 == null || (int)val2.KindOfCall != 3)
				{
					continue;
				}
				foreach (ICFCPin item in (IEnumerable)val2.Inputs)
				{
					ICFCPin val3 = item;
					ICFCText textForPin = Common.GetTextForPin(val3);
					if (val.CodeToExecute.Contains(textForPin.Text))
					{
						int num = val.CodeToExecute.IndexOf(textForPin.Text, StringComparison.InvariantCultureIgnoreCase);
						int num2 = val.CodeToExecute.IndexOf(';', num);
						if (num >= 0 && num2 >= 0 && val.CodeToExecute.Substring(num, num2 - num + 1).TrimEnd().Contains(":="))
						{
							_forceValueCache[((ICFCItem)val3).Id] = ((ICFCItem)textForPin).Id;
						}
					}
				}
			}
		}
		catch
		{
		}
	}

	private void OnControlZoomFactorChanged(object sender, EventArgs e)
	{
		AdjustMonitoringArea();
	}

	private void OnAttributsChanged(object sender, EventArgs e)
	{
		if (!Control.IsDisposed && Host.AttemptToModify())
		{
			_cachedGridSize = -1;
			Host.RoutingImplementationObject.RoutingPaths.Clear();
			InvalidateAll();
			Validate();
		}
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey.Name == OptionsHelper.OptionKey.Name && !Control.IsDisposed)
		{
			UpdateOptions();
		}
	}

	private void UpdateOptions()
	{
		_bShowGridPoints = OptionsHelper.DisplayGrid;
		_lineColors = OptionsHelper.LineColors;
		_bRefreshColors = true;
		if (InlineMonitoring != null)
		{
			InlineMonitoring.Refill(Host, bRefillAlways: true);
			AdjustMonitoringArea();
		}
		if (ShowBoxIcon != OptionsHelper.ShowBoxIcon && Host.AttemptToModify())
		{
			ShowBoxIcon = OptionsHelper.ShowBoxIcon;
			Host.RoutingImplementationObject.RoutingPaths.Clear();
			InvalidateAll();
			Validate();
		}
		Attrs.Update();
		_scrollTime = DateTime.Now;
	}

	private void OnObjectMgrProjectLoadFinished(object sender, ProjectLoadFinishedEventArgs e)
	{
		RebuildForcedValueCache();
		_scrollTime = DateTime.Now;
	}

	private void OnLMMSignatureChanged(object sender, SignatureChangedEventArgs e)
	{
		_scrollTime = DateTime.Now;
	}

	private void OnControlMouseWheel(object sender, MouseEventArgs e)
	{
		_scrollTime = DateTime.Now;
		AdjustMonitoringArea();
	}

	private void OnControlScroll(object sender, ScrollEventArgs e)
	{
		_scrollTime = DateTime.Now;
		AdjustMonitoringArea();
	}

	private void OnDoubleClick(object sender, EventArgs e)
	{
		if (InlineMonitoring != null && OptionsHelper.PrepareValuesOnline)
		{
			Point pointControl = Control.PointToClient(System.Windows.Forms.Control.MousePosition);
			Point pointCanvas = Control.PointToCanvas(pointControl);
			WatchBox watchBoxAt = InlineMonitoring.GetWatchBoxAt(pointCanvas);
			_ = Control.Parent;
			if (watchBoxAt != null && watchBoxAt.Item is ICFCElement)
			{
				watchBoxAt.PrepareValue();
			}
		}
	}

	private void OnPaintOverlay(object sender, PaintEventArgs e)
	{
		if (PaintRoutingButton)
		{
			Control.FilterRect = ExplicitRoutingButtonBounds;
			Icon icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(ExplictRoutingCommand), "_3S.CoDeSys.CFCEditor.Resources.ExplicitRoutingSmallBackground.ico");
			Brush brush = null;
			_collisionIds = _routingTable.GetCollisionConnectionIds().ToArray();
			int num = ((_collisionIds != null) ? _collisionIds.Count() : 0);
			brush = ((num != 0) ? Brushes.Red : Brushes.LightGreen);
			e.Graphics.FillRectangle(brush, ExplicitRoutingButtonBounds.X - 2, ExplicitRoutingButtonBounds.Y - 2, ExplicitRoutingButtonBounds.Width + 4, ExplicitRoutingButtonBounds.Height + 4);
			ControlPaint.DrawButton(e.Graphics, ExplicitRoutingButtonBounds, ButtonState.Flat);
			e.Graphics.DrawIcon(icon, ExplicitRoutingButtonBounds.Left + (ExplicitRoutingButtonBounds.Width - 16) / 2, ExplicitRoutingButtonBounds.Top + (ExplicitRoutingButtonBounds.Height - 16) / 2);
		}
		else
		{
			Control.FilterRect = null;
		}
	}

	private Point GetGridPointMousePosition()
	{
		Point mousePosition = System.Windows.Forms.Control.MousePosition;
		Point pointControl = Control.PointToClient(mousePosition);
		Point point = Control.PointToCanvas(pointControl);
		return PixelToGrid(point);
	}

	internal void HandleCurrentImplementationObjectReplaced(ICFCImplementationObject implObj, bool changed)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		if (changed && implObj is ICFCImplementationObject2)
		{
			Control.AutoUpdateCanvasSize = ((ICFCImplementationObject2)implObj).AutoSizeCanvas;
			if (!Control.AutoUpdateCanvasSize)
			{
				Control.CanvasSize = GridToPixel(((ICFCImplementationObject2)implObj).CanvasSize);
			}
		}
	}

	public void Reload()
	{
		InvalidateAll();
		Validate();
		if (InlineMonitoring != null)
		{
			InlineMonitoring.Refill(Host, bRefillAlways: true);
			AdjustMonitoringArea();
		}
		if (!OptionsHelper.FontChanged || _bFontChangedHandled || _routingTable == null)
		{
			return;
		}
		IEnumerable<long> collisionConnectionIds = _routingTable.GetCollisionConnectionIds();
		if (collisionConnectionIds != null && collisionConnectionIds.Count() > 0 && Host.AttemptToModify())
		{
			foreach (long item in collisionConnectionIds)
			{
				ICFCItem obj = ((ICFCImplementationObject)Host.RoutingImplementationObject).Find(item);
				ICFCConnection val = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
				if (val != null)
				{
					Common.RemoveConnectionOutOfRoutingTable(Host.RoutingImplementationObject.RoutingPaths, val, bConnectionDeleted: false);
				}
			}
			Validate();
			_bFontChangedHandled = true;
		}
		else
		{
			_bFontChangedHandled = true;
		}
	}

	public void Save(bool bCommit)
	{
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		foreach (GfxCell selectedCell in Control.SelectedCells)
		{
			if (!(selectedCell is CFCTextCell))
			{
				continue;
			}
			if (selectedCell is CFCSynEdTextCell && Host is CFCEditor)
			{
				if (!((CFCEditor)Host).MessageIndicationController.DuringUpdateLanguageModel)
				{
					((CFCTextCell)selectedCell).EndEdit(!bCommit, bByKeyboard: false);
				}
			}
			else
			{
				((CFCTextCell)selectedCell).EndEdit(!bCommit, bByKeyboard: false);
			}
		}
		if (Host.ImplementationObject is ICFCImplementationObject2)
		{
			((ICFCImplementationObject2)Host.ImplementationObject).AutoSizeCanvas = Control.AutoUpdateCanvasSize;
			((ICFCImplementationObject2)Host.ImplementationObject).CanvasSize = PixelToGrid(Control.CanvasSize);
		}
	}

	public void InvalidateAll()
	{
		_allItemsAreInvalid = true;
	}

	public void Invalidate(long nItemId, bool bInclConnections)
	{
		_invalidItems.Add(nItemId);
		if (!bInclConnections)
		{
			return;
		}
		ICFCItem obj = Host.ImplementationObject.Find(nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val == null)
		{
			return;
		}
		foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(Host.ImplementationObject, val))
		{
			_invalidConnections.Add(((ICFCItem)associatedConnection).Id);
			if (!_cells.TryGetValue(associatedConnection.SourcePinId, out var value) || !(value is GfxCell))
			{
				continue;
			}
			Point point = PixelToGrid((value as GfxCell).AbsoluteLocation);
			foreach (long connectionId in _routingTable.GetConnectionIds(point.X, point.Y))
			{
				_invalidConnections.Add(connectionId);
			}
		}
	}

	public void Validate()
	{
		//IL_06de: Unknown result type (might be due to invalid IL or missing references)
		//IL_06e8: Expected O, but got Unknown
		//IL_0795: Unknown result type (might be due to invalid IL or missing references)
		//IL_079f: Expected O, but got Unknown
		if (_duringValidate || _updateCount > 0)
		{
			return;
		}
		try
		{
			_duringValidate = true;
			Control.BeginUpdate();
			Control.BeginMultiSelection();
			ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: true);
			ICFCRoutingImplementationObject routingImplementationObject = Host.RoutingImplementationObject;
			if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1)
			{
				ICFCItem obj = Host.ImplementationObject.Find(Host.SelectedPageIds[0]);
				ICFCPage val = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
				Debug.Assert(val != null);
				_pageSize = ((ICFCItem)val).Bounds.Size;
				_pageMarginWidth = val.MarginWidth;
				if (_pageSize.Width <= 0)
				{
					_pageSize.Width = OptionsHelper.DefaultPageWidth;
				}
				if (_pageSize.Height <= 0)
				{
					_pageSize.Height = OptionsHelper.DefaultPageHeight;
				}
				if (_pageMarginWidth <= 0)
				{
					_pageMarginWidth = OptionsHelper.DefaultMarginWidth;
				}
				_pageSize.Width *= GridSize;
				_pageSize.Height *= GridSize;
				_pageMarginWidth *= GridSize;
				Control.CanvasSize = new Size(_pageSize.Width + 2 * GridSize, _pageSize.Height + 2 * GridSize);
				Control.MinimumCanvasSize = new Size(_pageSize.Width + 2 * GridSize, _pageSize.Height + 2 * GridSize);
				Control.AutoUpdateCanvasSize = true;
				Control.DanglingCellsArea = new DanglingCellsArea(new Rectangle(_pageMarginWidth, 3 * GridSize, _pageSize.Width - 2 * _pageMarginWidth, _pageSize.Height - 4 * GridSize), mustFullyContain: true);
			}
			else
			{
				Control.DanglingCellsArea = null;
			}
			long[] selectedItems = SelectedItems;
			if (_allItemsAreInvalid)
			{
				foreach (GfxCell value in _cells.Values)
				{
					if (value is CFCTextCell)
					{
						((CFCTextCell)value).EndEdit(bCancel: true, bByKeyboard: false);
						((CFCTextCell)value).AfterEdit -= OnTextCellAfterEdit;
						((CFCTextCell)value).TextChanged -= OnTextCellTextChanged;
						((CFCTextCell)value).BeforeEdit -= OnTextCellBeforeEdit;
						((CFCTextCell)value).EditDone -= OnTextCellEditDone;
					}
				}
				Control.Cells.Clear();
				_cells.Clear();
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)new ElementPaintVisitor(this));
				using Graphics graphics = Control.CreateGraphics();
				if (PrintMode)
				{
					graphics.PageUnit = GraphicsUnit.Millimeter;
					graphics.PageScale = 0.1f;
				}
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)new LayoutVisitor(this, graphics));
			}
			else
			{
				IEnumerable<ICFCPage> enumerable = null;
				Hashtable hashtable = new Hashtable();
				Hashtable hashtable2 = new Hashtable();
				if (((IEnumerable)reducedImplementationObject.Items).OfType<ICFCPage>().Count() > 0)
				{
					enumerable = ((IEnumerable)reducedImplementationObject.Items).OfType<ICFCPage>();
				}
				foreach (long invalidItem in _invalidItems)
				{
					ICFCItem val2 = reducedImplementationObject.Find(invalidItem);
					while (val2 != null && val2.OwningList != null && val2.OwningList.Owner is ICFCItem)
					{
						object owner = val2.OwningList.Owner;
						val2 = (ICFCItem)((owner is ICFCItem) ? owner : null);
					}
					CFCCell cFCCell = null;
					if (_cells.ContainsKey(invalidItem))
					{
						cFCCell = (CFCCell)(object)_cells[invalidItem];
					}
					while (cFCCell != null && cFCCell.Parent != null)
					{
						cFCCell = (CFCCell)cFCCell.Parent;
					}
					if (val2 != null || cFCCell != null)
					{
						if (val2 != null)
						{
							hashtable2[val2.Id] = val2.Id;
						}
						if (cFCCell != null && !hashtable2.ContainsKey(cFCCell.ItemId))
						{
							hashtable2[cFCCell.ItemId] = cFCCell.ItemId;
						}
					}
					if (cFCCell != null && cFCCell != null)
					{
						hashtable[cFCCell.ItemId] = cFCCell.ItemId;
					}
				}
				foreach (long key in hashtable.Keys)
				{
					GfxCell gfxCell2 = (GfxCell)(object)_cells[key];
					_cells.Remove(key);
					Control.Cells.Remove(gfxCell2);
					RemoveCells(gfxCell2.Cells);
				}
				LHashSet<long> lHashSet = new LHashSet<long>();
				foreach (long key2 in hashtable2.Keys)
				{
					lHashSet.Add(key2);
				}
				if (enumerable != null && enumerable.Count() > 0)
				{
					foreach (ICFCPage item in enumerable)
					{
						lHashSet.Add(((ICFCItem)item).Id);
					}
				}
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)new ElementPaintVisitor(this, lHashSet));
				using Graphics graphics2 = Control.CreateGraphics();
				if (PrintMode)
				{
					graphics2.PageUnit = GraphicsUnit.Millimeter;
					graphics2.PageScale = 0.1f;
				}
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)new LayoutVisitor(this, graphics2));
			}
			if (PrintMode)
			{
				Debug.Assert(_printImpl != null);
				ConnectionRoutingVisitor connectionRoutingVisitor = new ConnectionRoutingVisitor(this, null);
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)connectionRoutingVisitor);
				_routingTable = connectionRoutingVisitor.RoutingTable;
				if (reducedImplementationObject is ICFCRoutingImplementationObject)
				{
					_routingTable.RouteAllConnections(null, null, _printImpl, null, Common.GetSelectedPageId(Host), _invalidConnections);
					OnRoutingDone(new CFCRoutingEventArgs(Host.ProjectHandle, Host.ObjectGuid));
					CheckCollisionPins();
				}
			}
			else
			{
				ConnectionRoutingVisitor connectionRoutingVisitor2 = new ConnectionRoutingVisitor(this, null);
				reducedImplementationObject.Accept((ICFCItemVisitor)(object)connectionRoutingVisitor2);
				_routingTable = connectionRoutingVisitor2.RoutingTable;
				_routingTable.RouteAllConnections(DateTime.Now + MAXIMUM_COMPLEX_ROUTING_TIMESPAN, MAXIMUM_SINGLE_CONNECTION_ROUTING_TIMESPAN, routingImplementationObject, ((CFCEditor)Host).RoutingWithTimeout ? new TimeSpan?(MAXIMUM_ADVANCED_ROUTING_TIMESPAN) : null, Common.GetSelectedPageId(Host), _invalidConnections);
				OnRoutingDone(new CFCRoutingEventArgs(Host.ProjectHandle, Host.ObjectGuid));
				IEnumerable<long> collisionConnectionIds = _routingTable.GetCollisionConnectionIds();
				if (collisionConnectionIds != null && collisionConnectionIds.Count() > 0)
				{
					foreach (long item2 in collisionConnectionIds)
					{
						ICFCItem obj2 = reducedImplementationObject.Find(item2);
						ICFCConnection val3 = (ICFCConnection)(object)((obj2 is ICFCConnection) ? obj2 : null);
						if (val3 != null)
						{
							if (GetCellForItem(val3.SourcePinId) is CFCPinCell cFCPinCell)
							{
								cFCPinCell.IsCollisionDetected = true;
							}
							if (GetCellForItem(val3.DestinationPinId) is CFCPinCell cFCPinCell2)
							{
								cFCPinCell2.IsCollisionDetected = true;
							}
						}
					}
				}
			}
			CheckCollisionPins();
			Select(selectedItems, bEnsureVisible: false);
			if (Host.AdviseRoutingMode == AdviseToRoutingMode.AdviseUser && routingImplementationObject != null && !_bAdviseUserDialogShownDuringValidate)
			{
				Common.CheckUserForAdvancedRoutingExplicit();
				_bAdviseUserDialogShownDuringValidate = true;
			}
		}
		finally
		{
			if (Host is CFCEditor)
			{
				((CFCEditor)Host).RoutingWithTimeout = true;
			}
			Control.EndUpdate();
			Control.EndMultiSelection();
			_duringValidate = false;
			_invalidItems.Clear();
			_invalidConnections.Clear();
			_allItemsAreInvalid = false;
			CheckOverlappingPins();
		}
	}

	private void CheckCollisionPins()
	{
		IEnumerable<CFCPinCell> enumerable = _cells.Values.OfType<CFCPinCell>();
		IEnumerable<long> collisionsIds = _routingTable.GetCollisionConnectionIds();
		ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
		if (enumerable == null || enumerable.Count() <= 0)
		{
			return;
		}
		foreach (CFCPinCell item in enumerable.Where((CFCPinCell p) => p.IsCollisionDetected))
		{
			ICFCItem obj = reducedImplementationObject.Find(item.ItemId);
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val == null)
			{
				ICFCItem obj2 = reducedImplementationObject.Find((item.Parent as CFCCell).ItemId);
				ICFCElement val2 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
				if (val2 != null)
				{
					if (val2.Inputs.IndexOf(item.ItemId) >= 0)
					{
						ICFCItem obj3 = val2.Inputs[val2.Inputs.IndexOf(item.ItemId)];
						val = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
					}
					else if (val2.Outputs.IndexOf(item.ItemId) >= 0)
					{
						ICFCItem obj4 = val2.Outputs[val2.Outputs.IndexOf(item.ItemId)];
						val = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
					}
				}
			}
			if (val != null && !Common.GetAssociatedConnections(Host.GetReducedImplementationObject(includePage: false), val).Any((ICFCConnection p) => collisionsIds.Any((long t) => t == ((ICFCItem)p).Id)))
			{
				item.IsCollisionDetected = false;
			}
		}
	}

	private void RemoveCells(GfxCellCollection cells)
	{
		foreach (GfxCell cell in cells)
		{
			if (cell is CFCCell cFCCell)
			{
				_cells.Remove(cFCCell.ItemId);
				Control.Cells.Remove(cFCCell);
				if (cFCCell.Cells != null && cFCCell.Cells.Count > 0)
				{
					RemoveCells(cFCCell.Cells);
				}
			}
		}
	}

	public void AddCell(CFCCell cell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		_cells[cell.ItemId] = (IGfxCell)(object)cell;
		if (cell is CFCTextCell)
		{
			((CFCTextCell)cell).BeforeEdit += OnTextCellBeforeEdit;
			((CFCTextCell)cell).EditDone += OnTextCellEditDone;
			((CFCTextCell)cell).AfterEdit += OnTextCellAfterEdit;
			((CFCTextCell)cell).TextChanged += OnTextCellTextChanged;
		}
		else
		{
			if (!(cell is CFCPinCell))
			{
				return;
			}
			ICFCItem obj = Host.ImplementationObject.Find(cell.ItemId);
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val != null)
			{
				IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(Host.ImplementationObject, val);
				((CFCPinCell)cell).Pen = GetPenForConnection(associatedConnections.Select((ICFCConnection p) => ((ICFCItem)p).Id), (InlineMonitoring != null) ? InlineMonitoring.MonitoredConnections : null);
				if (((CFCPinCell)cell).Pen == null)
				{
					((CFCPinCell)cell).Pen = Common.PEN_DEFAULT;
				}
			}
		}
	}

	public GfxCell GetCellForItem(long nItemId)
	{
		_cells.TryGetValue(nItemId, out var value);
		return value as GfxCell;
	}

	IGfxCell ICFCViewModel.GetCellForItem(long itemId)
	{
		_cells.TryGetValue(itemId, out var value);
		return value;
	}

	public Rectangle PixelToGrid(Rectangle rect)
	{
		return new Rectangle(rect.X / GridSize, rect.Y / GridSize, rect.Width / GridSize, rect.Height / GridSize);
	}

	public Point PixelToGrid(Point point)
	{
		return new Point(point.X / GridSize, point.Y / GridSize);
	}

	public Size PixelToGrid(Size size)
	{
		return new Size(size.Width / GridSize, size.Height / GridSize);
	}

	public Rectangle GridToPixel(Rectangle rect)
	{
		return new Rectangle(rect.X * GridSize, rect.Y * GridSize, rect.Width * GridSize, rect.Height * GridSize);
	}

	public Point GridToPixel(Point point)
	{
		return new Point(point.X * GridSize, point.Y * GridSize);
	}

	public Size GridToPixel(Size size)
	{
		return new Size(size.Width * GridSize, size.Height * GridSize);
	}

	public void Select(long nItemId, bool bEnsureVisible)
	{
		Select(new long[1] { nItemId }, bEnsureVisible);
	}

	public void Select(long[] itemIds, bool bEnsureVisible)
	{
		try
		{
			if (itemIds == null)
			{
				throw new ArgumentNullException("itemIds");
			}
			Control.BeginUpdate();
			Control.BeginMultiSelection();
			Array.Sort(itemIds);
			LList<GfxCell> lList = new LList<GfxCell>();
			foreach (long key in _cells.Keys)
			{
				if (Array.BinarySearch(itemIds, key) >= 0)
				{
					GfxCell cellForItem = GetCellForItem(key);
					Debug.Assert(cellForItem != null);
					cellForItem.Selected = true;
					lList.Add(cellForItem);
				}
			}
			if (bEnsureVisible && lList != null && lList.Count > 0)
			{
				Control.EnsureVisible(lList.ToArray());
			}
		}
		finally
		{
			Control.EndUpdate();
			Control.EndMultiSelection();
		}
	}

	public void SelectAll()
	{
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0098: Expected O, but got Unknown
		try
		{
			_bDuringSelectAll = true;
			Control.BeginUpdate();
			Control.BeginMultiSelection();
			foreach (CFCCell value in _cells.Values)
			{
				if (value is CFCBasicElementCell)
				{
					value.Selected = true;
				}
			}
		}
		finally
		{
			Control.EndUpdate();
			Control.EndMultiSelection();
			_bDuringSelectAll = false;
			Host.RaiseSelectionChanged(new CFCSelectionChangedEventArgs((IList<long>)SelectedItems));
		}
	}

	public void DeselectAll()
	{
		foreach (GfxCell selectedCell in Control.SelectedCells)
		{
			if (selectedCell is CFCTextCell)
			{
				((CFCTextCell)selectedCell).EndEdit(bCancel: false, bByKeyboard: false);
			}
		}
		Control.DeselectAll();
	}

	internal void BeginUpdate(bool structuralChanges)
	{
		Control.BeginUpdate();
		if (structuralChanges)
		{
			_updateCount++;
		}
	}

	internal void EndUpdate(bool structuralChanges)
	{
		if (structuralChanges)
		{
			_updateCount = Math.Max(0, _updateCount - 1);
			if (_updateCount == 0)
			{
				Validate();
			}
		}
		Control.EndUpdate();
		_selectedUnroutableConnnections.Clear();
	}

	public Point SnapToGrid(Point point)
	{
		return new Point(point.X / GridSize * GridSize, point.Y / GridSize * GridSize);
	}

	private void InvalidateBuddies(ICFCElement element)
	{
		foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(Host.ImplementationObject, element))
		{
			ICFCItem val = Host.ImplementationObject.Find(associatedConnection.SourcePinId);
			if (val != null)
			{
				while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
				{
					object owner = val.OwningList.Owner;
					val = (ICFCItem)((owner is ICFCItem) ? owner : null);
					Invalidate(val.Id, bInclConnections: true);
				}
				Invalidate(val.Id, bInclConnections: true);
			}
			ICFCItem val2 = Host.ImplementationObject.Find(associatedConnection.DestinationPinId);
			if (val2 != null)
			{
				while (val2 != null && val2.OwningList != null && val2.OwningList.Owner is ICFCItem)
				{
					object owner2 = val2.OwningList.Owner;
					val2 = (ICFCItem)((owner2 is ICFCItem) ? owner2 : null);
					Invalidate(val2.Id, bInclConnections: false);
				}
				Invalidate(val2.Id, bInclConnections: false);
			}
		}
		Validate();
	}

	internal void HandleItemAdded(CFCItemEventArgs e)
	{
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Expected O, but got Unknown
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		if (!IgnoreItemChangedEvents)
		{
			ICFCItem val = e.Item;
			while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
			{
				object owner = val.OwningList.Owner;
				val = (ICFCItem)((owner is ICFCItem) ? owner : null);
				Invalidate(val.Id, bInclConnections: false);
			}
			if (val is ICFCElement)
			{
				InvalidateBuddies((ICFCElement)val);
			}
			else if (val is ICFCConnection)
			{
				Invalidate(((ICFCConnection)val).SourcePinId, bInclConnections: false);
				Invalidate(((ICFCConnection)val).DestinationPinId, bInclConnections: false);
			}
			Invalidate(e.Item.Id, bInclConnections: false);
			Validate();
		}
	}

	internal void HandleItemChanged(CFCItemChangedEventArgs e)
	{
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Expected O, but got Unknown
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		if (!IgnoreItemChangedEvents)
		{
			ICFCItem val = e.Item;
			while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
			{
				object owner = val.OwningList.Owner;
				val = (ICFCItem)((owner is ICFCItem) ? owner : null);
				Invalidate(val.Id, bInclConnections: false);
			}
			if (val is ICFCElement)
			{
				InvalidateBuddies((ICFCElement)val);
			}
			else if (val is ICFCConnection)
			{
				Invalidate(((ICFCConnection)val).SourcePinId, bInclConnections: true);
				Invalidate(((ICFCConnection)val).DestinationPinId, bInclConnections: true);
			}
			Invalidate(e.Item.Id, bInclConnections: false);
			Validate();
		}
	}

	internal void HandleItemRemoved(CFCItemEventArgs e)
	{
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Expected O, but got Unknown
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		if (!IgnoreItemChangedEvents)
		{
			ICFCItem val = e.Item;
			while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
			{
				object owner = val.OwningList.Owner;
				val = (ICFCItem)((owner is ICFCItem) ? owner : null);
				Invalidate(val.Id, bInclConnections: false);
			}
			if (val is ICFCElement)
			{
				InvalidateBuddies((ICFCElement)val);
			}
			else if (val is ICFCConnection)
			{
				Invalidate(((ICFCConnection)val).SourcePinId, bInclConnections: false);
				Invalidate(((ICFCConnection)val).DestinationPinId, bInclConnections: false);
			}
			Invalidate(e.Item.Id, bInclConnections: false);
			Validate();
		}
	}

	private void OnTextCellBeforeEdit(object sender, CancelEventArgs e)
	{
		if (sender is CFCTextCell)
		{
			EnableGroupByCFCTextCell(sender as CFCTextCell, bEnable: true);
		}
	}

	private void EnableGroupByCFCTextCell(CFCTextCell textCell, bool bEnable)
	{
		GfxCell parent = textCell.Parent;
		while (parent != null && parent.Parent != null)
		{
			parent = parent.Parent;
		}
		if (parent == null || !(parent is CFCBasicElementCell))
		{
			return;
		}
		ICFCItem5 parentItem = default(ICFCItem5);
		ref ICFCItem5 reference = ref parentItem;
		ICFCItem obj = Host.ImplementationObject.Find(((CFCBasicElementCell)parent).ItemId);
		reference = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
		if (parentItem == null || !parentItem.IsPartOfAGroup)
		{
			return;
		}
		foreach (long item in from p in ((IEnumerable)Host.ImplementationObject.Items).OfType<ICFCItem5>().Where(delegate(ICFCItem5 item)
			{
				Guid? elementGroupId = item.ElementGroupId;
				Guid? elementGroupId2 = parentItem.ElementGroupId;
				if (elementGroupId.HasValue != elementGroupId2.HasValue)
				{
					return false;
				}
				return !elementGroupId.HasValue || elementGroupId.GetValueOrDefault() == elementGroupId2.GetValueOrDefault();
			})
			select ((ICFCItem)p).Id)
		{
			if (GetCellForItem(item) is CFCBasicElementCell cFCBasicElementCell)
			{
				cFCBasicElementCell.GroupEnabled = bEnable;
			}
		}
	}

	private void OnTextCellEditDone(object sender, EventArgs e)
	{
		if (sender is CFCTextCell)
		{
			EnableGroupByCFCTextCell(sender as CFCTextCell, bEnable: false);
		}
	}

	private void OnTextCellAfterEdit(object sender, AfterEditCancelEventArgs e)
	{
		if (!Host.AttemptToModify())
		{
			e.Cancel = true;
		}
	}

	internal void OnTextCellTextChanged(object sender, GfxCellTextChangedEventArgs e)
	{
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ac: Expected O, but got Unknown
		//IL_0578: Unknown result type (might be due to invalid IL or missing references)
		//IL_057d: Unknown result type (might be due to invalid IL or missing references)
		//IL_057f: Unknown result type (might be due to invalid IL or missing references)
		//IL_05aa: Expected I4, but got Unknown
		//IL_05cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_05ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0145: Expected O, but got Unknown
		//IL_0337: Unknown result type (might be due to invalid IL or missing references)
		//IL_033d: Expected O, but got Unknown
		//IL_025c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0457: Unknown result type (might be due to invalid IL or missing references)
		//IL_04e5: Unknown result type (might be due to invalid IL or missing references)
		//IL_04a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0838: Unknown result type (might be due to invalid IL or missing references)
		//IL_0871: Unknown result type (might be due to invalid IL or missing references)
		//IL_087b: Expected O, but got Unknown
		try
		{
			if (!Host.AttemptToModify())
			{
				return;
			}
			Host.BeginCompoundAction();
			CFCTextCell cFCTextCell = sender as CFCTextCell;
			Debug.Assert(cFCTextCell != null);
			ICFCItem obj = Host.ImplementationObject.Find(cFCTextCell.ItemId);
			ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			Debug.Assert(val != null);
			Debug.Assert(((ICFCItem)val).OwningList != null);
			Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, ((ICFCItem)val).Id, e.NewText, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
			if (!(((ICFCItem)val).OwningList.Owner is ICFCElement))
			{
				return;
			}
			ICFCElement val2 = (ICFCElement)((ICFCItem)val).OwningList.Owner;
			bool flag = false;
			string text = null;
			string text2 = null;
			Guid guid = TypeGuidAttribute.FromObject((object)val2).Guid;
			if (guid == APEnvironment.CFCInputElementTypeGuid)
			{
				flag = true;
				ICFCPin val3 = (ICFCPin)((val2.Outputs != null && val2.Outputs.Count > 0) ? /*isinst with value type is only supported in some contexts*/: null);
				Debug.Assert(val3 != null);
				ICFCPin val4 = null;
				if (Host.ImplementationObject.Items != null)
				{
					foreach (ICFCItem item in (IEnumerable)Host.ImplementationObject.Items)
					{
						object obj2 = (object)item;
						ICFCConnection val5 = (ICFCConnection)((obj2 is ICFCConnection) ? obj2 : null);
						if (val5 != null && val5.SourcePin == val3)
						{
							val4 = val5.DestinationPin;
							break;
						}
					}
				}
				if (val4 != null)
				{
					IPreCompileContext precompileContext = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
					ItemInfo itemInfo = ((precompileContext != null) ? Common.GetItemInfoForPin(precompileContext, val4, Host.ObjectGuid, Host.ProjectHandle) : null);
					text2 = ((itemInfo != null && itemInfo.Type != null) ? ((object)itemInfo.Type).ToString() : null);
					if (text2 != null && itemInfo.Namespace != null && itemInfo.QualifiedOnly)
					{
						text2 = itemInfo.Namespace + "." + text2;
					}
				}
				if (text2 == null)
				{
					ICFCItem5 val6 = (ICFCItem5)((val4 != null && ((ICFCItem)val4).OwningList != null) ? /*isinst with value type is only supported in some contexts*/: null);
					if (val6 != null)
					{
						ICFCText textForPin = Common.GetTextForPin(val4);
						if (val6 is ICFCElement && ((ICFCElement)val6).HasEnEno && textForPin != null && textForPin.Text.Equals("EN", StringComparison.OrdinalIgnoreCase))
						{
							text2 = "BOOL";
						}
						else
						{
							text = ((val6 != null) ? ((ICFCItem3)val6).StatementsNoErrors : null);
						}
					}
					else
					{
						text = ((val6 != null) ? ((ICFCItem3)val6).StatementsNoErrors : null);
					}
				}
				text2 = Common.GetParamsBaseType(text2);
			}
			else if (guid == APEnvironment.CFCOutputElementTypeGuid)
			{
				flag = true;
				ICFCPin val7 = (ICFCPin)((val2.Inputs != null && val2.Inputs.Count > 0) ? /*isinst with value type is only supported in some contexts*/: null);
				Debug.Assert(val7 != null);
				ICFCPin val8 = null;
				if (Host.ImplementationObject.Items != null)
				{
					foreach (ICFCItem item2 in (IEnumerable)Host.ImplementationObject.Items)
					{
						object obj3 = (object)item2;
						ICFCConnection val9 = (ICFCConnection)((obj3 is ICFCConnection) ? obj3 : null);
						if (val9 != null && val9.DestinationPin == val7)
						{
							val8 = val9.SourcePin;
							break;
						}
					}
				}
				if (val8 != null)
				{
					IPreCompileContext precompileContext2 = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
					ItemInfo itemInfo2 = ((precompileContext2 != null) ? Common.GetItemInfoForPin(precompileContext2, val8, Host.ObjectGuid, Host.ProjectHandle) : null);
					text2 = ((itemInfo2 != null && itemInfo2.Type != null) ? ((object)itemInfo2.Type).ToString() : null);
					if (text2 != null && itemInfo2.Namespace != null && itemInfo2.QualifiedOnly)
					{
						text2 = itemInfo2.Namespace + "." + text2;
					}
				}
				if (text2 == null)
				{
					ICFCItem3 val10 = (ICFCItem3)((val8 != null && ((ICFCItem)val8).OwningList != null) ? /*isinst with value type is only supported in some contexts*/: null);
					if (val10 != null)
					{
						ICFCText textForPin2 = Common.GetTextForPin(val8);
						if (val10 is ICFCElement && ((ICFCElement)val10).HasEnEno && textForPin2 != null && textForPin2.Text.Equals("ENO", StringComparison.OrdinalIgnoreCase))
						{
							text2 = "BOOL";
						}
						else
						{
							LStringBuilder lStringBuilder = new LStringBuilder();
							if (val10 != null)
							{
								lStringBuilder.AppendLine(val10.StatementsNoErrors);
							}
							if (val2 != null)
							{
								lStringBuilder.AppendLine(((ICFCItem3)val2).StatementsNoErrors);
							}
							text = lStringBuilder.ToString();
						}
					}
					else
					{
						LStringBuilder lStringBuilder2 = new LStringBuilder();
						if (val10 != null)
						{
							lStringBuilder2.AppendLine(val10.StatementsNoErrors);
						}
						if (val2 != null)
						{
							lStringBuilder2.AppendLine(((ICFCItem3)val2).StatementsNoErrors);
						}
						text = lStringBuilder2.ToString();
					}
				}
			}
			else if (guid == APEnvironment.CFCBoxElementTypeGuid)
			{
				if (val == val2.Texts[val2.Inputs.Count + val2.Outputs.Count])
				{
					HandleBoxTypeChanged(((ICFCItem)val2).Id);
				}
				else if (val == val2.Texts[val2.Inputs.Count + val2.Outputs.Count + 1])
				{
					flag = true;
					KindOfCall kindOfCall = val2.KindOfCall;
					switch ((int)kindOfCall)
					{
					default:
						text2 = ((ICFCText)val2.Texts[val2.Inputs.Count + val2.Outputs.Count]).Text;
						break;
					case 5:
					case 6:
					case 7:
					case 8:
					{
						text2 = ((ICFCText)val2.Texts[val2.Inputs.Count + val2.Outputs.Count]).Text;
						string typePrefix = Common.GetTypePrefix(text2, Host.ObjectGuid);
						if (!string.IsNullOrEmpty(typePrefix))
						{
							text2 = typePrefix;
							break;
						}
						int num = text2.LastIndexOf('.');
						if (num >= 0)
						{
							text2 = text2.Substring(0, num);
						}
						break;
					}
					}
				}
				else
				{
					int num2 = val2.Texts.IndexOf((ICFCItem)(object)val);
					if (num2 >= 0 && num2 < val2.Inputs.Count)
					{
						HandleInputTextChanged(((ICFCItem)val2).Id);
					}
				}
			}
			else if (guid == APEnvironment.CFCComposerElementTypeGuid)
			{
				if (val == val2.Texts[val2.Inputs.Count])
				{
					HandleComposerTypeChanged(((ICFCItem)val2).Id);
				}
			}
			else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
			{
				if (val == val2.Texts[0])
				{
					HandleSelectorTypeChanged(((ICFCItem)val2).Id);
				}
			}
			else if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
			{
				if (val == val2.Texts[0])
				{
					HandleSourceConnectionMarkChanged(((ICFCItem)val2).Id, e.OldText);
				}
			}
			else if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid && val == val2.Texts[0])
			{
				HandleSinkConnectionMarkChanged(((ICFCItem)val2).Id, e.OldText);
			}
			if (val2 != null)
			{
				LList<ICFCConnection> lList = new LList<ICFCConnection>(Common.GetAssociatedConnections(Host.ImplementationObject, val2));
				LList<ICFCConnection> lList2 = new LList<ICFCConnection>();
				foreach (ICFCConnection item3 in lList)
				{
					if (item3.DestinationPin == null || ((ICFCItem)item3.DestinationPin).OwningList == null || ((ICFCItem)item3.DestinationPin).OwningList.Owner == null || !(((ICFCItem)item3.DestinationPin).OwningList.Owner is ICFCElement) || !(TypeGuidAttribute.FromObject(((ICFCItem)item3.DestinationPin).OwningList.Owner).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid))
					{
						continue;
					}
					object owner = ((ICFCItem)item3.DestinationPin).OwningList.Owner;
					ICFCElement val11 = (ICFCElement)((owner is ICFCElement) ? owner : null);
					foreach (ICFCItem sinkConnectionMark in Common.GetSinkConnectionMarks(Host.ImplementationObject, ((ICFCText)val11.Texts[0]).Text))
					{
						if (sinkConnectionMark is ICFCElement)
						{
							lList2.AddRange(Common.GetAssociatedConnections(Host.ImplementationObject, (ICFCElement)sinkConnectionMark));
						}
					}
				}
				lList.AddRange(lList2);
				RefillConnectionColorTable(lList, bIncludeColorMapping: true);
			}
			bool flag2 = Common.IsVariableExpression(val.Text);
			if (!flag2)
			{
				text = val.Text;
			}
			if (!flag || !SmartCodingOptionsHelper.EnableAutoDeclare)
			{
				return;
			}
			IAutoDeclareService4 val12 = APEnvironment.CreateAutoDeclareService();
			Debug.Assert(val12 != null);
			if (text2 == null)
			{
				if (string.IsNullOrEmpty(text))
				{
					text = val.Text;
				}
				text = "{implicit on}" + text;
				IAutoDeclare[] adResults = val12.Invoke2(Host.ProjectHandle, Host.ObjectGuid, text, false, (string)null, flag2 ? val.Text : null);
				RefactorTextFromAutoDeclare(val, adResults);
			}
			else if (val12 != null && cFCTextCell is CFCSynEdTextCell && ((CFCSynEdTextCell)cFCTextCell).AutoTextPrepared && Host is CFCEditor && val.Text == ((CFCEditor)Host).LastAutoName)
			{
				IAutoDeclare[] array = val12.Invoke2(Host.ProjectHandle, Host.ObjectGuid, val.Text, false, text2, (string)null);
				if (array == null && val2 != null)
				{
					ChangeInstanceTextOfBox(((ICFCItem)val2).Id, "???", bModifiable: true, bRecordForUndo: true);
				}
				else if (array.Length == 1 && array[0].Name != ((CFCEditor)Host).LastAutoName)
				{
					ChangeInstanceTextOfBox(((ICFCItem)val2).Id, array[0].Name, bModifiable: true, bRecordForUndo: true);
				}
				((CFCEditor)Host).LastAutoName = string.Empty;
				((CFCSynEdTextCell)cFCTextCell).AutoTextPrepared = false;
			}
			else
			{
				IAutoDeclare[] adResults2 = val12.Invoke2(Host.ProjectHandle, Host.ObjectGuid, val.Text, false, text2, flag2 ? val.Text : null);
				RefactorTextFromAutoDeclare(val, adResults2);
			}
		}
		finally
		{
			Host.EndCompoundAction();
		}
	}

	private void RefactorTextFromAutoDeclare(ICFCText text, IAutoDeclare[] adResults)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		if (adResults == null)
		{
			return;
		}
		string text2 = text.Text;
		foreach (IAutoDeclare val in adResults)
		{
			if (val is IAutoDeclare5 && !string.IsNullOrEmpty(((IAutoDeclare5)val).OriginalName))
			{
				text2 = text2.Replace(((IAutoDeclare5)val).OriginalName, val.Name);
			}
		}
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, ((ICFCItem)text).Id, text2, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
	}

	internal void HandleInstanceTextChanged(long boxId)
	{
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0237: Unknown result type (might be due to invalid IL or missing references)
		//IL_023e: Invalid comparison between Unknown and I4
		ICFCItem obj = Host.ImplementationObject.Find(boxId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		string text = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count]).Text;
		string text2 = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count + 1]).Text;
		try
		{
			if (!string.IsNullOrEmpty(text2) && val.Parameters != null && val.Parameters.Count > 0)
			{
				ISignature signature = ((ICompileContextCommon)Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid)).GetSignature(Host.ObjectGuid);
				Debug.Assert(signature != null);
				IVariable[] all = signature.All;
				foreach (IVariable val2 in all)
				{
					if (!val2.OrgName.Equals(text2, StringComparison.InvariantCultureIgnoreCase) || !(val2.Initial is IStructureInitialization))
					{
						continue;
					}
					IExpression initial = val2.Initial;
					IStructureInitialization val3 = (IStructureInitialization)(object)((initial is IStructureInitialization) ? initial : null);
					if (val3.CompoInits == null || val3.CompoInits.Length == 0)
					{
						continue;
					}
					IAssignmentExpression[] compoInits = val3.CompoInits;
					foreach (IAssignmentExpression ae in compoInits)
					{
						ICFCParameter2 val4 = ((IEnumerable)val.Parameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => (int)p.Origin == 0 && ((ICFCParameter)p).Identifier.Equals(((IExprement)ae.LValue).ToString(), StringComparison.InvariantCultureIgnoreCase));
						if (val4 != null && ae.RValue != null && Host.AttemptToModify())
						{
							Host.PerformAction((IUndoableAction)(object)new ChangeParameterAction(Host, (ICFCParameter)(object)val4, ((IExprement)ae.RValue).ToString()), recordForUndo: false, restoreOldSelection: false);
						}
					}
				}
			}
			IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, text, bForceLoadLibraries: true);
			Debug.Assert(enumerable != null);
			if (!enumerable.Any())
			{
				return;
			}
			ISignature2 val5 = enumerable.First();
			for (int num = ((ISignature)val5).AllInputs.Length - 1; num >= 0; num--)
			{
				if ((int)((ISignature)val5).POUType == 88 && ((ISignature)val5).AllInputs[num].HasAttribute("input_constant"))
				{
					ICFCParameter2 parameterFromSignature = Common.GetParameterFromSignature(text2, ((ISignature)val5).AllInputs[num]);
					if (parameterFromSignature != null)
					{
						ICFCParameter2 val6 = ((IEnumerable)val.Parameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => (int)p.Origin == 0 && ((ICFCParameter)p).Identifier.Equals(((ICFCParameter)parameterFromSignature).Identifier, StringComparison.InvariantCultureIgnoreCase));
						if (val6 == null)
						{
							if (Host.AttemptToModify())
							{
								AddParameter(boxId, (ICFCParameter)(object)parameterFromSignature, bPreparedParameter: false, bRecordForUndo: false);
							}
						}
						else
						{
							val6.Category = parameterFromSignature.Category;
							val6.Unit = parameterFromSignature.Unit;
							val6.Min = parameterFromSignature.Min;
							val6.Max = parameterFromSignature.Max;
							val6.Description = parameterFromSignature.Description;
						}
					}
				}
			}
		}
		catch
		{
		}
	}

	internal void HandleTimer()
	{
		if (_currentHoverPosition == _currentMousePosition)
		{
			if (!_hovered && _windowInFront && DateTime.Now.Ticks - _hoverStartTicks >= 2500000)
			{
				ProcessMouseHover();
				_hovered = true;
			}
		}
		else
		{
			_currentHoverPosition = _currentMousePosition;
			_hoverStartTicks = DateTime.Now.Ticks;
			_hovered = false;
		}
		Control.RectangleToCanvas(Control.Bounds);
		if (_scrollTime.HasValue && !ReadOnly)
		{
			DateTime now = DateTime.Now;
			DateTime? scrollTime = _scrollTime;
			if (now - scrollTime > COLOR_TABLE_RECREATION_TIMESPAN)
			{
				Control.Repaint();
				_bRefreshColors = true;
				return;
			}
		}
		_bRefreshColors = false;
	}

	private Point MakeCenterPoint(Point pt, int gridSize)
	{
		return new Point(pt.X + gridSize / 2, pt.Y + gridSize / 2);
	}

	private void OnAdditionalPaint(object sender, PaintEventArgs e)
	{
		//IL_045f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0464: Unknown result type (might be due to invalid IL or missing references)
		//IL_0466: Unknown result type (might be due to invalid IL or missing references)
		//IL_046a: Unknown result type (might be due to invalid IL or missing references)
		//IL_046d: Invalid comparison between Unknown and I4
		//IL_072f: Unknown result type (might be due to invalid IL or missing references)
		//IL_073b: Expected O, but got Unknown
		Rectangle rectangle = Control.RectangleToCanvas(Control.Bounds);
		Host.GetReducedImplementationObject(includePage: false);
		if (rectangle != _lastVisibleCanvas)
		{
			_lastVisibleCanvas = rectangle;
		}
		if (_bRefreshColors)
		{
			RefillConnectionColorTable(Common.GetPageConnections(this, rectangle), bIncludeColorMapping: true);
			_scrollTime = null;
			_bRefreshColors = false;
		}
		LHashSet<long> selectedConnectionIds = GetSelectedConnectionIds();
		if (_routingTable != null)
		{
			IEnumerable<long> colls = _routingTable.GetCollisionConnectionIds();
			LList<ICFCMonitoringConnection> monitoredConnections = ((InlineMonitoring == null) ? new LList<ICFCMonitoringConnection>() : InlineMonitoring.MonitoredConnections);
			Rectangle rectangle2 = PixelToGrid(e.ClipRectangle);
			for (int i = rectangle2.Left - 1; i <= rectangle2.Left + rectangle2.Width + 1; i++)
			{
				int j;
				for (j = rectangle2.Top - 1; j <= rectangle2.Top + rectangle2.Height + 1; j++)
				{
					LList<long> lList = new LList<long>();
					IEnumerable<long> leftConnectionIds = _routingTable.GetLeftConnectionIds(i, j);
					lList.AddRange(leftConnectionIds.Where((long p) => colls.Contains(p)));
					IEnumerable<long> topConnectionIds = _routingTable.GetTopConnectionIds(i, j);
					lList.AddRange(topConnectionIds.Where((long p) => colls.Contains(p)));
					IEnumerable<long> rightConnectionIds = _routingTable.GetRightConnectionIds(i, j);
					lList.AddRange(rightConnectionIds.Where((long p) => colls.Contains(p)));
					IEnumerable<long> bottomConnectionIds = _routingTable.GetBottomConnectionIds(i, j);
					lList.AddRange(bottomConnectionIds.Where((long p) => colls.Contains(p)));
					bool joint = _routingTable.IsJoint(i, j);
					bool flag = _routingTable.IsControlpoint(i, j);
					bool bDrawControlPointUnconditionally = false;
					if (flag)
					{
						foreach (long item2 in selectedConnectionIds)
						{
							ICFCRoutingConnection val = Common.CreateCFCRoutingConnection(item2, Host);
							ICFCPoint[] points = Host.RoutingImplementationObject.RoutingPaths.GetPoints(val);
							if (points != null && points.Any((ICFCPoint p) => p.IsControlpoint && p.X == i && p.Y == j))
							{
								bDrawControlPointUnconditionally = true;
							}
						}
					}
					Color? shadowColor = GetShadowColor(leftConnectionIds, selectedConnectionIds, lList);
					Color? shadowColor2 = GetShadowColor(topConnectionIds, selectedConnectionIds, lList);
					Color? shadowColor3 = GetShadowColor(rightConnectionIds, selectedConnectionIds, lList);
					Color? shadowColor4 = GetShadowColor(bottomConnectionIds, selectedConnectionIds, lList);
					DrawShadows(e.Graphics, new Point(i, j), shadowColor, shadowColor2, shadowColor3, shadowColor4);
					Pen penForConnection = GetPenForConnection(leftConnectionIds, monitoredConnections);
					Pen penForConnection2 = GetPenForConnection(topConnectionIds, monitoredConnections);
					Pen penForConnection3 = GetPenForConnection(rightConnectionIds, monitoredConnections);
					Pen penForConnection4 = GetPenForConnection(bottomConnectionIds, monitoredConnections);
					DrawConnection(e.Graphics, new Point(i, j), penForConnection, penForConnection2, penForConnection3, penForConnection4, joint, flag, bDrawControlPointUnconditionally);
				}
			}
		}
		if (_lineSegment != null && _bPaintRubberline)
		{
			Point gridPointMousePosition = GetGridPointMousePosition();
			Pen pen = new Pen(Brushes.Gray);
			pen.DashStyle = DashStyle.DashDot;
			Orientation orientation = _lineSegment.Orientation;
			if ((int)orientation != 0)
			{
				if ((int)orientation == 1)
				{
					int num = gridPointMousePosition.X - _lineSegment.StartPoint.X;
					Point point = MakeCenterPoint(GridToPixel(new Point(_lineSegment.StartPoint.X + num, _lineSegment.StartPoint.Y)), GridSize);
					Point point2 = MakeCenterPoint(GridToPixel(new Point(_lineSegment.EndPoint.X + num, _lineSegment.EndPoint.Y)), GridSize);
					e.Graphics.DrawLine(pen, MakeCenterPoint(GridToPixel(_lineSegment.StartPoint.ToPoint()), GridSize), point);
					e.Graphics.DrawLine(pen, point, point2);
					e.Graphics.DrawLine(pen, point2, MakeCenterPoint(GridToPixel(_lineSegment.EndPoint.ToPoint()), GridSize));
				}
			}
			else
			{
				int num = gridPointMousePosition.Y - _lineSegment.StartPoint.Y;
				Point point = MakeCenterPoint(GridToPixel(new Point(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y + num)), GridSize);
				Point point2 = MakeCenterPoint(GridToPixel(new Point(_lineSegment.EndPoint.X, _lineSegment.EndPoint.Y + num)), GridSize);
				e.Graphics.DrawLine(pen, MakeCenterPoint(GridToPixel(_lineSegment.StartPoint.ToPoint()), GridSize), point);
				e.Graphics.DrawLine(pen, point, point2);
				e.Graphics.DrawLine(pen, point2, MakeCenterPoint(GridToPixel(_lineSegment.EndPoint.ToPoint()), GridSize));
			}
		}
		if (InlineMonitoring != null)
		{
			foreach (WatchBox watchBox in InlineMonitoring.GetWatchBoxes())
			{
				ICFCItem item = watchBox.Item;
				Debug.Assert(item != null);
				GfxCell cellForItem = GetCellForItem(item.Id);
				if (cellForItem == null)
				{
					continue;
				}
				if (cellForItem is CFCTextCell)
				{
					GfxCell parent = cellForItem.Parent;
					if (parent != null)
					{
						if (item.OwningList != null && item.OwningList.Owner != null && item.OwningList.Owner is ICFCElement && Common.IsElementTextInputText((ICFCElement)item.OwningList.Owner, item))
						{
							watchBox.Location = new Point(parent.AbsoluteLocation.X - watchBox.Size.Width, parent.AbsoluteLocation.Y + (cellForItem.Top - GridSize / 2) + 1);
						}
						else
						{
							watchBox.Location = new Point(parent.AbsoluteLocation.X + cellForItem.Right + 1, parent.AbsoluteLocation.Y + (cellForItem.Top - GridSize / 2) + 1);
						}
					}
				}
				else
				{
					watchBox.Location = new Point(cellForItem.Right + 1, cellForItem.Top - GridSize / 2 + 1);
				}
				if (!InlineMonitoring.CheckWatchboxOverlap(watchBox))
				{
					watchBox.Paint(e.Graphics, GridSize, Color.White);
				}
			}
		}
		if (_routingTable == null)
		{
			return;
		}
		foreach (UnroutableConnection unroutableConnection in _routingTable.UnroutableConnections)
		{
			Point pt = GridToPixel(unroutableConnection.StartPoint);
			Point pt2 = GridToPixel(unroutableConnection.EndPoint);
			pt.Offset(GridSize / 2, GridSize / 2);
			pt2.Offset(GridSize / 2, GridSize / 2);
			if (_selectedUnroutableConnnections.Contains(unroutableConnection.ConnectionId))
			{
				e.Graphics.DrawLine(new Pen(Color.DarkRed, 4f), pt, pt2);
				e.Graphics.DrawLine(Pens.DarkGray, pt, pt2);
			}
			else
			{
				e.Graphics.DrawLine(Pens.DarkGray, pt, pt2);
			}
		}
		if (Host.SelectedPageIds != null)
		{
			string text = ((Host.SelectedPageIds.Length == 0) ? Strings.NoPageSelected : ((Host.SelectedPageIds.Length <= 1) ? null : Strings.MultiplePagesSelected));
			if (text != null)
			{
				StringFormat stringFormat = new StringFormat();
				stringFormat.LineAlignment = StringAlignment.Center;
				stringFormat.Alignment = StringAlignment.Center;
				e.Graphics.DrawString(text, Control.Font, Brushes.Black, Control.ClientRectangle, stringFormat);
			}
		}
		if (!(Host.RoutingImplementationObject.RoutingPaths is ICFCConnectionPathTable3))
		{
			return;
		}
		foreach (long item3 in selectedConnectionIds)
		{
			ICFCItem obj = Host.ImplementationObject.Find(item3);
			ICFCConnection val2 = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
			ICFCConnectionPathTable routingPaths = Host.RoutingImplementationObject.RoutingPaths;
			ICFCRoutingConnection connection = ((ICFCConnectionPathTable3)((routingPaths is ICFCConnectionPathTable3) ? routingPaths : null)).GetConnection(item3);
			ICFCRoutingConnection2 val3 = (ICFCRoutingConnection2)(object)((connection is ICFCRoutingConnection2) ? connection : null);
			if (val3 == null)
			{
				continue;
			}
			if (val3 != null && !val3.IsLocked)
			{
				Control.PadLockRectangles.Remove(val2.SourcePinId);
				Control.PadLockRectangles.Remove(val2.DestinationPinId);
			}
			else
			{
				if (val2 == null)
				{
					continue;
				}
				LList<CFCPinCell> lList2 = new LList<CFCPinCell>();
				GfxCell cellForItem2 = GetCellForItem(val2.DestinationPinId);
				if (cellForItem2 != null && cellForItem2 is CFCPinCell)
				{
					lList2.Add(cellForItem2 as CFCPinCell);
				}
				cellForItem2 = GetCellForItem(val2.SourcePinId);
				if (cellForItem2 != null && cellForItem2 is CFCPinCell)
				{
					lList2.Add(cellForItem2 as CFCPinCell);
				}
				foreach (CFCPinCell item4 in lList2)
				{
					item4.DrawPadLock(e);
				}
			}
		}
	}

	private LHashSet<long> GetSelectedConnectionIds()
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			ICFCConnection val = (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
			if (val == null)
			{
				return false;
			}
			GfxCell cellForItem = GetCellForItem(val.SourcePinId);
			if (cellForItem != null && cellForItem.Selected)
			{
				return true;
			}
			GfxCell cellForItem2 = GetCellForItem(val.DestinationPinId);
			return (cellForItem2 != null && cellForItem2.Selected) ? true : false;
		});
		Host.ImplementationObject.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		LHashSet<long> lHashSet = new LHashSet<long>();
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			lHashSet.Add(item.Id);
		}
		return lHashSet;
	}

	private void DrawShadows(Graphics graphics, Point point, Color? leftShadowColor, Color? topShadowColor, Color? rightShadowColor, Color? bottomShadowColor)
	{
		//IL_00e1: Unknown result type (might be due to invalid IL or missing references)
		if (leftShadowColor.HasValue || topShadowColor.HasValue || rightShadowColor.HasValue || bottomShadowColor.HasValue)
		{
			Point point2 = GridToPixel(point);
			Point point3 = new Point(point2.X, point2.Y + GridSize / 2);
			Point point4 = new Point(point2.X + GridSize / 2, point2.Y);
			Point point5 = new Point(point2.X + GridSize, point2.Y + GridSize / 2);
			Point point6 = new Point(point2.X + GridSize / 2, point2.Y + GridSize);
			Point point7 = new Point(point2.X + GridSize / 2, point2.Y + GridSize / 2);
			_routingTable.GetPointFlags(point);
			if (leftShadowColor.HasValue && topShadowColor.HasValue && rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point4 }, leftShadowColor.Value, new Point(-1, -1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point4 }, leftShadowColor.Value, new Point(1, -1));
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point6 }, leftShadowColor.Value, new Point(-1, 1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point6 }, leftShadowColor.Value, new Point(1, 1));
			}
			else if (leftShadowColor.HasValue && topShadowColor.HasValue && rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point3, point5, leftShadowColor.Value, bVertical: false, bHorizontal: true, LineShadowMode.Below);
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point4 }, leftShadowColor.Value, new Point(-1, -1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point4 }, leftShadowColor.Value, new Point(1, -1));
			}
			else if (leftShadowColor.HasValue && !topShadowColor.HasValue && rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point3, point5, leftShadowColor.Value, bVertical: false, bHorizontal: true, LineShadowMode.Above);
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point6 }, leftShadowColor.Value, new Point(-1, 1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point6 }, leftShadowColor.Value, new Point(1, 1));
			}
			else if (leftShadowColor.HasValue && topShadowColor.HasValue && !rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point4, point6, leftShadowColor.Value, bVertical: true, bHorizontal: false, LineShadowMode.Right);
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point4 }, leftShadowColor.Value, new Point(-1, -1));
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point6 }, leftShadowColor.Value, new Point(-1, 1));
			}
			else if (!leftShadowColor.HasValue && topShadowColor.HasValue && rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point4, point6, topShadowColor.Value, bVertical: true, bHorizontal: false, LineShadowMode.Left);
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point4 }, topShadowColor.Value, new Point(1, -1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point6 }, topShadowColor.Value, new Point(1, 1));
			}
			else if (leftShadowColor.HasValue && topShadowColor.HasValue && !rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point4 }, topShadowColor.Value, new Point(-1, -1));
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point4 }, topShadowColor.Value, new Point(1, 1));
			}
			else if (leftShadowColor.HasValue && !topShadowColor.HasValue && !rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point6 }, leftShadowColor.Value, new Point(-1, 1));
				DrawCornerShadow(graphics, new Point[3] { point3, point7, point6 }, leftShadowColor.Value, new Point(1, -1));
			}
			else if (!leftShadowColor.HasValue && topShadowColor.HasValue && rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point4 }, topShadowColor.Value, new Point(1, -1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point4 }, topShadowColor.Value, new Point(-1, 1));
			}
			else if (!leftShadowColor.HasValue && !topShadowColor.HasValue && rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point6 }, rightShadowColor.Value, new Point(1, 1));
				DrawCornerShadow(graphics, new Point[3] { point5, point7, point6 }, rightShadowColor.Value, new Point(-1, -1));
			}
			else if (leftShadowColor.HasValue && !topShadowColor.HasValue && rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point3, point5, rightShadowColor.Value, bVertical: false, bHorizontal: true, LineShadowMode.Full);
			}
			else if (!leftShadowColor.HasValue && topShadowColor.HasValue && !rightShadowColor.HasValue && bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point4, point6, topShadowColor.Value, bVertical: true, bHorizontal: false, LineShadowMode.Full);
			}
			else if (!leftShadowColor.HasValue && !topShadowColor.HasValue && rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point7, point5, rightShadowColor.Value, bVertical: false, bHorizontal: true, LineShadowMode.Full);
			}
			else if (leftShadowColor.HasValue && !topShadowColor.HasValue && !rightShadowColor.HasValue && !bottomShadowColor.HasValue)
			{
				DrawLineShadow(graphics, point3, point7, leftShadowColor.Value, bVertical: false, bHorizontal: true, LineShadowMode.Full);
			}
		}
	}

	private void DrawCornerShadow(Graphics g, Point[] points, Color shadowColor, Point offset)
	{
		Debug.Assert(g != null);
		bool flag = true;
		Point[] array = (Point[])points.Clone();
		if (points.Length != 3)
		{
			return;
		}
		for (int i = 0; i < Common.SHADOW_WIDTH; i++)
		{
			for (int j = 0; j < array.Length; j++)
			{
				switch (j)
				{
				case 0:
					array[j].Y += (flag ? (Common.SHADOW_DISTANCE * offset.Y) : offset.Y);
					break;
				case 1:
					array[j].Y += (flag ? (Common.SHADOW_DISTANCE * offset.Y) : offset.Y);
					array[j].X += (flag ? (Common.SHADOW_DISTANCE * offset.X) : offset.X);
					break;
				case 2:
					array[j].X += (flag ? (Common.SHADOW_DISTANCE * offset.X) : offset.X);
					break;
				}
			}
			flag = false;
			using Pen pen = new Pen(Color.FromArgb(255 - 255 * i / Common.SHADOW_WIDTH, shadowColor));
			g.DrawLines(pen, array);
		}
	}

	private Color? GetShadowColor(IEnumerable<long> connectionIds, LHashSet<long> selectedConnectionIds, IEnumerable<long> collisionConnectionIds)
	{
		Color? result = null;
		foreach (long connectionId in connectionIds)
		{
			if (collisionConnectionIds.Contains(connectionId))
			{
				result = Common.SHADOW_COLLISION_COLOR;
				return result;
			}
			if (selectedConnectionIds.Contains(connectionId))
			{
				result = Common.SHADOW_COLOR;
				return result;
			}
		}
		return result;
	}

	private Pen GetPenForConnection(IEnumerable<long> connectionIds, LList<ICFCMonitoringConnection> monitoredConnections)
	{
		Pen pen = null;
		if (_connectionColorTable != null)
		{
			foreach (long connectionId in connectionIds)
			{
				if (InlineMonitoring != null && monitoredConnections != null && monitoredConnections.Any((ICFCMonitoringConnection p) => p.ConnectionId == connectionId))
				{
					Pen penForConnection = Common.GetPenForConnection(monitoredConnections.First((ICFCMonitoringConnection p) => p.ConnectionId == connectionId));
					if (penForConnection != null)
					{
						return penForConnection;
					}
				}
				pen = (Pen)_connectionColorTable[connectionId];
				if (pen == null)
				{
					pen = new Pen(Color.Black);
				}
			}
		}
		else if (connectionIds.Count() > 0)
		{
			pen = (pen = new Pen(Color.Black));
		}
		return pen;
	}

	private IEnumerable<long> GetInvisibleCollisionConnections(ICFCImplementationObject implementationObject, IEnumerable<long> collisionConnections, Rectangle visibleCanvas)
	{
		if (collisionConnections == null || collisionConnections.Count() == 0 || implementationObject == null)
		{
			yield break;
		}
		foreach (long connectionId in collisionConnections)
		{
			ICFCItem obj = implementationObject.Find(connectionId);
			ICFCConnection connection = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
			if (connection != null)
			{
				GfxCell cellForItem = GetCellForItem(connection.SourcePinId);
				Rectangle rect = cellForItem.RectangleToCanvas(cellForItem.DisplayRectangle);
				if (cellForItem != null && !visibleCanvas.Contains(rect))
				{
					yield return connectionId;
				}
				GfxCell cellForItem2 = GetCellForItem(connection.DestinationPinId);
				rect = cellForItem2.RectangleToCanvas(cellForItem2.DisplayRectangle);
				if (cellForItem2 != null && !visibleCanvas.Contains(rect))
				{
					yield return connectionId;
				}
			}
		}
	}

	private void OnAdditionalPaintBelow(object sender, PaintEventArgs e)
	{
		if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1)
		{
			if (!PrintMode)
			{
				using (Brush brush = new HatchBrush(HatchStyle.BackwardDiagonal, Color.Black, Color.DarkGray))
				{
					e.Graphics.FillRectangle(brush, 0, 0, 32000, 32000);
				}
				e.Graphics.FillRectangle(Brushes.White, 0, 0, _pageSize.Width, _pageSize.Height);
				e.Graphics.DrawLine(Pens.Black, _pageSize.Width, 0, _pageSize.Width, _pageSize.Height);
				e.Graphics.DrawLine(Pens.Black, 0, _pageSize.Height, _pageSize.Width, _pageSize.Height);
			}
			int num = 2 * GridSize;
			int height = _pageSize.Height - 2 * GridSize;
			e.Graphics.FillRectangle(Brushes.LightGray, 0, num, _pageMarginWidth, height);
			e.Graphics.DrawLine(Pens.Gray, _pageMarginWidth - 1, num, _pageMarginWidth - 1, _pageSize.Height);
			e.Graphics.DrawLine(Pens.DarkGray, _pageMarginWidth, num, _pageMarginWidth, _pageSize.Height);
			e.Graphics.FillRectangle(Brushes.LightGray, _pageSize.Width - _pageMarginWidth, num, _pageMarginWidth, height);
			e.Graphics.DrawLine(Pens.Gray, _pageSize.Width - _pageMarginWidth + 1, num, _pageSize.Width - _pageMarginWidth + 1, _pageSize.Height);
			e.Graphics.DrawLine(Pens.DarkGray, _pageSize.Width - _pageMarginWidth, num, _pageSize.Width - _pageMarginWidth, _pageSize.Height);
		}
		if (!_bShowGridPoints)
		{
			return;
		}
		Rectangle rectangle = PixelToGrid(e.ClipRectangle);
		for (int i = rectangle.Left; i < rectangle.Left + rectangle.Width + 1; i++)
		{
			for (int j = rectangle.Top; j < rectangle.Top + rectangle.Height + 1; j++)
			{
				bool bEmphasize = (i > 0 && i % 10 == 0) || (j > 0 && j % 10 == 0);
				Point point = GridToPixel(new Point(i, j));
				if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1)
				{
					if (new Rectangle(_pageMarginWidth, 2 * GridSize, _pageSize.Width - 2 * _pageMarginWidth, _pageSize.Height - 2 * GridSize).Contains(point))
					{
						DrawGridPoint(e, point, bEmphasize);
					}
				}
				else
				{
					DrawGridPoint(e, point, bEmphasize);
				}
			}
		}
	}

	private void DrawGridPoint(PaintEventArgs e, Point pointControl, bool bEmphasize)
	{
		Point point = MakeCenterPoint(pointControl, GridSize);
		Pen pen = Pens.LightGray;
		if (bEmphasize)
		{
			pen = Pens.DarkGray;
		}
		e.Graphics.DrawEllipse(pen, point.X - 1, (float)point.Y - 0.5f, 1f, 1f);
	}

	private Pen GetPenForType(TypeClass? type)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		Pen result = new Pen(Color.Black);
		if (type.HasValue && OptionsHelper.LineColors.TryGetValue(type.Value, out var value))
		{
			result = new Pen(value);
		}
		return result;
	}

	private void DrawConnection(Graphics g, Point source, Point destination, Pen pen, bool joint)
	{
		g.DrawLine(pen, source, destination);
		if (joint)
		{
			g.FillEllipse(Brushes.Black, source.X - 2, source.Y - 2, 4, 4);
		}
	}

	private void DrawLineShadow(Graphics g, Point firstPoint, Point secondPoint, Color shadowColor, bool bVertical, bool bHorizontal, LineShadowMode mode)
	{
		Debug.Assert(g != null);
		for (int i = 0; i < Common.SHADOW_WIDTH; i++)
		{
			using Pen pen = new Pen(Color.FromArgb(255 - 255 * i / Common.SHADOW_WIDTH, shadowColor));
			if (bHorizontal)
			{
				if (mode.HasFlag(LineShadowMode.Above))
				{
					g.DrawLine(pen, firstPoint.X, firstPoint.Y - Common.SHADOW_DISTANCE - i, secondPoint.X, secondPoint.Y - Common.SHADOW_DISTANCE - i);
				}
				if (mode.HasFlag(LineShadowMode.Below))
				{
					g.DrawLine(pen, firstPoint.X, firstPoint.Y + Common.SHADOW_DISTANCE + i, secondPoint.X, secondPoint.Y + Common.SHADOW_DISTANCE + i);
				}
			}
			if (bVertical)
			{
				if (mode.HasFlag(LineShadowMode.Left))
				{
					g.DrawLine(pen, firstPoint.X - Common.SHADOW_DISTANCE - i, firstPoint.Y, secondPoint.X - Common.SHADOW_DISTANCE - i, secondPoint.Y);
				}
				if (mode.HasFlag(LineShadowMode.Right))
				{
					g.DrawLine(pen, firstPoint.X + Common.SHADOW_DISTANCE + i, firstPoint.Y, secondPoint.X + Common.SHADOW_DISTANCE + i, secondPoint.Y);
				}
			}
		}
	}

	private void DrawConnection(Graphics g, Point point, Pen leftPen, Pen topPen, Pen rightPen, Pen bottomPen, bool joint, bool controlPoint, bool bDrawControlPointUnconditionally)
	{
		if (leftPen == null && topPen == null && rightPen == null && bottomPen == null)
		{
			return;
		}
		Point point2 = GridToPixel(point);
		Point pt = new Point(point2.X, point2.Y + GridSize / 2);
		Point pt2 = new Point(point2.X + GridSize / 2, point2.Y);
		Point pt3 = new Point(point2.X + GridSize, point2.Y + GridSize / 2);
		Point pt4 = new Point(point2.X + GridSize / 2, point2.Y + GridSize);
		Point point3 = new Point(point2.X + GridSize / 2, point2.Y + GridSize / 2);
		LList<Pen> lList = new LList<Pen>();
		if (leftPen != null)
		{
			g.DrawLine(leftPen, point3, pt);
			lList.Add(leftPen);
		}
		if (topPen != null)
		{
			g.DrawLine(topPen, point3, pt2);
			lList.Add(topPen);
		}
		if (rightPen != null)
		{
			g.DrawLine(rightPen, point3, pt3);
			lList.Add(rightPen);
		}
		if (bottomPen != null)
		{
			g.DrawLine(bottomPen, point3, pt4);
			lList.Add(bottomPen);
		}
		if (joint)
		{
			if (InlineMonitoring != null)
			{
				Rectangle rect = new Rectangle(point3.X - 6, point3.Y - 6, 12, 12);
				if (lList.Contains(Common.PEN_MONITORING_BOOL_FALSE))
				{
					g.FillEllipse(Common.PEN_MONITORING_BOOL_FALSE.Brush, rect);
				}
				else if (lList.Contains(Common.PEN_MONITORING_BOOL_TRUE))
				{
					g.FillEllipse(Common.PEN_MONITORING_BOOL_TRUE.Brush, rect);
				}
				else
				{
					g.FillEllipse(Brushes.Black, point3.X - 2, point3.Y - 2, 4, 4);
				}
			}
			else
			{
				g.FillEllipse(Brushes.Black, point3.X - 2, point3.Y - 2, 4, 4);
			}
		}
		if (controlPoint && bDrawControlPointUnconditionally)
		{
			DrawControlPoint(g, point3);
		}
		else if (controlPoint)
		{
			if (lList.Any((Pen p) => p.Color == Common.PEN_SELECTEDCONNECTION.Color && p.Width == Common.PEN_SELECTEDCONNECTION.Width))
			{
				DrawControlPoint(g, point3);
			}
			else if (_lineSegment != null && _lineSegment.StartPoint.X == point.X && _lineSegment.StartPoint.Y == point.Y)
			{
				DrawControlPoint(g, point3);
			}
			else if (_lineSegment != null && _lineSegment.EndPoint.X == point.X && _lineSegment.EndPoint.Y == point.Y)
			{
				DrawControlPoint(g, point3);
			}
		}
	}

	private void DrawControlPoint(Graphics g, Point ptCenter)
	{
		g.DrawEllipse(Pens.Black, ptCenter.X - 4, ptCenter.Y - 4, 8, 8);
		g.FillEllipse(Brushes.Orange, ptCenter.X - 4, ptCenter.Y - 4, 8, 8);
	}

	private void DrawConnection(Graphics g, Point point, Pen leftPen, Pen topPen, Pen rightPen, Pen bottomPen, bool joint, Pen collisionPen, bool collision)
	{
		Point point2 = GridToPixel(point);
		Point pt = new Point(point2.X, point2.Y + GridSize / 2);
		Point pt2 = new Point(point2.X + GridSize / 2, point2.Y);
		Point pt3 = new Point(point2.X + GridSize, point2.Y + GridSize / 2);
		Point pt4 = new Point(point2.X + GridSize / 2, point2.Y + GridSize);
		Point pt5 = new Point(point2.X + GridSize / 2, point2.Y + GridSize / 2);
		if (collision)
		{
			if (leftPen != null)
			{
				g.DrawLine(collisionPen, pt5, pt);
			}
			if (topPen != null)
			{
				g.DrawLine(collisionPen, pt5, pt2);
			}
			if (rightPen != null)
			{
				g.DrawLine(collisionPen, pt5, pt3);
			}
			if (bottomPen != null)
			{
				g.DrawLine(collisionPen, pt5, pt4);
			}
		}
		else
		{
			if (leftPen != null)
			{
				g.DrawLine(leftPen, pt5, pt);
			}
			if (topPen != null)
			{
				g.DrawLine(topPen, pt5, pt2);
			}
			if (rightPen != null)
			{
				g.DrawLine(rightPen, pt5, pt3);
			}
			if (bottomPen != null)
			{
				g.DrawLine(bottomPen, pt5, pt4);
			}
		}
		if (joint)
		{
			g.FillEllipse(Brushes.Black, pt5.X - 2, pt5.Y - 2, 4, 4);
		}
	}

	private void OnInlineMonitoringChanged(object sender, InlineMonitoringEventArgs e)
	{
		//IL_00a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Expected O, but got Unknown
		if (e.WatchBox.Size == Size.Empty)
		{
			Control.Repaint();
			return;
		}
		ICFCItem item = e.WatchBox.Item;
		Debug.Assert(item != null);
		GfxCell cellForItem = GetCellForItem(item.Id);
		Rectangle rectCanvas = Rectangle.Empty;
		if (cellForItem == null)
		{
			return;
		}
		if (cellForItem is CFCTextCell)
		{
			GfxCell parent = cellForItem.Parent;
			if (parent != null)
			{
				rectCanvas = ((item.OwningList == null || item.OwningList.Owner == null || !(item.OwningList.Owner is ICFCElement) || !Common.IsElementTextInputText((ICFCElement)item.OwningList.Owner, item)) ? new Rectangle(parent.AbsoluteLocation.X + cellForItem.Right + 1, parent.AbsoluteLocation.Y + (cellForItem.Top - GridSize / 2) + 1, e.WatchBox.Size.Width, e.WatchBox.Size.Height) : new Rectangle(parent.AbsoluteLocation.X - e.WatchBox.Size.Width, parent.AbsoluteLocation.Y + (cellForItem.Top - GridSize / 2) + 1, e.WatchBox.Size.Width, e.WatchBox.Size.Height));
			}
		}
		else
		{
			rectCanvas = new Rectangle(cellForItem.Right + 1, cellForItem.Top - GridSize / 2 + 1, e.WatchBox.Size.Width, e.WatchBox.Size.Height);
		}
		rectCanvas = Control.RectangleToControl(rectCanvas);
		Control.Invalidate();
		Control.Repaint();
	}

	private void OnSelectionChanged(object sender, EventArgs e)
	{
		//IL_0218: Unknown result type (might be due to invalid IL or missing references)
		//IL_0222: Expected O, but got Unknown
		//IL_00f3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		GfxCellCollection selectedCells = Control.SelectedCells;
		try
		{
			if (!_bDuringSelectionChanged && !Control.DuringMultiSelection && !Control.Disposing)
			{
				if (selectedCells != null && selectedCells.Count > 0 && ((IEnumerable)Host.ImplementationObject.Items).Cast<ICFCItem5>().Any((ICFCItem5 p) => p != null && p.IsPartOfAGroup))
				{
					_bDuringSelectionChanged = true;
					foreach (GfxCell item in selectedCells)
					{
						ICFCItem obj = Host.ImplementationObject.Find(((CFCCell)item).ItemId);
						ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
						if (val != null)
						{
							foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(Host.ImplementationObject, val))
							{
								if (associatedConnection is ICFCItem5 && ((ICFCItem5)associatedConnection).IsPartOfAGroup)
								{
									SelectGroup(((ICFCItem5)associatedConnection).ElementGroupId);
								}
							}
							continue;
						}
						GfxCell gfxCell = ((item.Parent != null) ? item.Parent : item);
						while (gfxCell != null && gfxCell.Parent != null)
						{
							gfxCell = gfxCell.Parent;
						}
						if (gfxCell != null && gfxCell is CFCCell)
						{
							ICFCItem obj2 = Host.ImplementationObject.Find(((CFCCell)gfxCell).ItemId);
							ICFCItem5 val2 = (ICFCItem5)(object)((obj2 is ICFCItem5) ? obj2 : null);
							if (val2 != null && val2.IsPartOfAGroup)
							{
								SelectGroup(val2.ElementGroupId);
							}
							else
							{
								_nSelectedGroup = null;
							}
						}
						else
						{
							_nSelectedGroup = null;
						}
					}
				}
				else
				{
					_nSelectedGroup = null;
				}
				_bDuringSelectionChanged = false;
				Control.Repaint();
			}
			_cachedSelection = null;
		}
		catch (Exception)
		{
			_bDuringSelectionChanged = false;
		}
		if (!_bDuringSelectAll)
		{
			Host.RaiseSelectionChanged(new CFCSelectionChangedEventArgs((IList<long>)SelectedItems));
		}
	}

	public void SelectGroup(Guid? groupId)
	{
		if (!groupId.HasValue)
		{
			return;
		}
		_nSelectedGroup = groupId.Value;
		IEnumerable<ICFCItem5> enumerable = ((IEnumerable)Host.ImplementationObject.Items).OfType<ICFCItem5>().Where(delegate(ICFCItem5 item)
		{
			Guid? elementGroupId = item.ElementGroupId;
			Guid? guid = groupId;
			if (elementGroupId.HasValue != guid.HasValue)
			{
				return false;
			}
			return !elementGroupId.HasValue || elementGroupId.GetValueOrDefault() == guid.GetValueOrDefault();
		});
		if (enumerable == null || enumerable.Count() <= 0)
		{
			return;
		}
		Control.BeginMultiSelection();
		foreach (ICFCItem5 item in enumerable)
		{
			GfxCell cellForItem = GetCellForItem(((ICFCItem)item).Id);
			if (cellForItem != null)
			{
				cellForItem.Selected = true;
			}
		}
		Control.EndMultiSelection();
	}

	private void OnMouseDown(object sender, MouseEventArgs e)
	{
		//IL_00bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cd: Invalid comparison between Unknown and I4
		//IL_00d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_011e: Expected I4, but got Unknown
		//IL_0372: Unknown result type (might be due to invalid IL or missing references)
		//IL_0376: Invalid comparison between Unknown and I4
		//IL_03ad: Unknown result type (might be due to invalid IL or missing references)
		if (ReadOnly)
		{
			return;
		}
		switch (e.Button)
		{
		case MouseButtons.Left:
		{
			Point pointControl = new Point(e.X, e.Y);
			Point point3 = Control.PointToCanvas(pointControl);
			GfxCell cellAt = Control.GetCellAt(point3);
			if (cellAt != null)
			{
				_dragLimitRect = new Rectangle(e.X - SystemInformation.DragSize.Width / 2, e.Y - SystemInformation.DragSize.Height / 2, SystemInformation.DragSize.Width, SystemInformation.DragSize.Height);
			}
			else
			{
				_dragLimitRect = Rectangle.Empty;
			}
			ItemType selectedToolBoxItem = Host.SelectedToolBoxItem;
			if ((int)selectedToolBoxItem != 0 && (int)selectedToolBoxItem != 1)
			{
				bool flag = false;
				switch (selectedToolBoxItem - 2)
				{
				case 3:
				case 4:
				case 5:
				case 6:
				case 7:
				case 8:
				case 9:
				case 15:
					if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point3)))
					{
						flag = true;
					}
					break;
				case 1:
					if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point3) || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point3)))
					{
						flag = true;
					}
					break;
				case 2:
					if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point3) || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point3)))
					{
						flag = true;
					}
					break;
				case 10:
				case 11:
					if (cellAt != null)
					{
						flag = true;
					}
					break;
				case 12:
					if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point3)))
					{
						flag = true;
					}
					break;
				case 13:
					if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point3)))
					{
						flag = true;
					}
					break;
				}
				if (!flag)
				{
					break;
				}
				long? num = null;
				ICFCText primaryText;
				if ((int)selectedToolBoxItem == 17)
				{
					ICFCCustomToolBoxItem selectedCustomToolBoxItem = Host.SelectedCustomToolBoxItem;
					if (selectedCustomToolBoxItem != null)
					{
						pointControl.X += GridSize;
						num = InsertNewCustomObject(selectedCustomToolBoxItem, pointControl, out primaryText);
					}
				}
				else
				{
					num = InsertNewObject(selectedToolBoxItem, new Point(e.X, e.Y), out primaryText);
				}
				if (num.HasValue)
				{
					SelectAndFocusNewlyInsertedId(num.Value);
				}
				Host.SelectPointerTool();
			}
			else
			{
				if (e.Clicks <= 1 || SelectedItems.Length == 0)
				{
					break;
				}
				long num2 = SelectedItems[0];
				cellAt = GetCellForItem(num2);
				if (!(cellAt is CFCBoxElementCell))
				{
					break;
				}
				ICFCItem obj = Host.ImplementationObject.Find(num2);
				ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				if (val == null)
				{
					break;
				}
				int num3 = val.Inputs.Count + val.Outputs.Count;
				ICFCItem obj2 = val.Texts[num3];
				ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
				if (!(GetCellForItem(((ICFCItem)val2).Id) is CFCTextCell cFCTextCell))
				{
					break;
				}
				cellAt.Selected = false;
				cFCTextCell.Selected = true;
				if (((IEngine)APEnvironment.Engine).CommandManager is ICommandManager2)
				{
					ICommandManager commandManager = ((IEngine)APEnvironment.Engine).CommandManager;
					ICommandManager2 val3 = (ICommandManager2)(object)((commandManager is ICommandManager2) ? commandManager : null);
					if (((ICommandManager)val3).GetCommand(Common.GUID_GOTODEFINITIONCOMMAND) != null)
					{
						_ = new string[0];
						val3.ExecuteStandardCommand(Common.GUID_GOTODEFINITIONCOMMAND, false);
					}
				}
				cFCTextCell.Selected = false;
				cellAt.Selected = true;
			}
			break;
		}
		case MouseButtons.Right:
		{
			Point point = new Point(e.X, e.Y);
			Point point2 = Control.PointToCanvas(point);
			SelectConnection(_mousePosition = PixelToGrid(point2));
			((IEngine)APEnvironment.Engine).Frame.DisplayContextMenu(Guid.Empty, (Guid[])null, (ContextMenuFilterCallback)null, (Control)Control, point);
			break;
		}
		}
	}

	private void OnMouseUp(object sender, MouseEventArgs e)
	{
		_dragLimitRect = Rectangle.Empty;
		Point point = new Point(e.X, e.Y);
		Point point2 = Control.PointToCanvas(point);
		Point pointGrid = PixelToGrid(point2);
		WatchBox watchBox = null;
		if (InlineMonitoring != null)
		{
			watchBox = InlineMonitoring.GetWatchBoxAt(point2);
		}
		if (watchBox == null && !Control.ZoomControlsContain(e.Location))
		{
			SelectConnection(pointGrid);
		}
		try
		{
			foreach (long selectedConnectionId in GetSelectedConnectionIds())
			{
				ICFCItem obj = Host.ImplementationObject.Find(selectedConnectionId);
				ICFCConnection val = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
				if (val != null)
				{
					if (_cells[val.SourcePinId] is CFCPinCell { PadLockRectangle: var padLockRectangle } && padLockRectangle.Contains(point) && Host is CFCEditor)
					{
						((CFCEditor)Host).UnlockConnections();
					}
					if (_cells[val.DestinationPinId] is CFCPinCell { PadLockRectangle: var padLockRectangle2 } && padLockRectangle2.Contains(point) && Host is CFCEditor)
					{
						((CFCEditor)Host).UnlockConnections();
					}
				}
			}
		}
		catch
		{
		}
		if (_lineSegment != null && _bPaintRubberline && Host.AttemptToModify())
		{
			ICFCRoutingImplementationObject routingImplementationObject = Host.RoutingImplementationObject;
			IEnumerable<long> connectionIds = _routingTable.GetConnectionIds(_lineSegment.EndPoint.X, _lineSegment.EndPoint.Y);
			_lineSegment.ExistingConnections = Common.GetRoutingConnectionsByConnectionIds(connectionIds, Host);
			MoveConnectionLineAction moveConnectionLineAction = new MoveConnectionLineAction(Host, _lineSegment, routingImplementationObject, pointGrid, _routingTable, this);
			if (!object.Equals(_lineSegment.StartPoint, moveConnectionLineAction.NewStartpoint) && !object.Equals(_lineSegment.EndPoint, moveConnectionLineAction.NewEndpoint))
			{
				Host.PerformAction((IUndoableAction)(object)moveConnectionLineAction, recordForUndo: true, restoreOldSelection: false);
				foreach (ICFCRoutingConnection existingConnection in _lineSegment.ExistingConnections)
				{
					ICFCItem obj3 = ((ICFCImplementationObject)routingImplementationObject).Find(existingConnection.ConnectionId);
					ICFCConnection val2 = (ICFCConnection)(object)((obj3 is ICFCConnection) ? obj3 : null);
					if (val2 != null)
					{
						Invalidate(val2.SourcePinId, bInclConnections: false);
						Invalidate(val2.DestinationPinId, bInclConnections: false);
					}
				}
			}
		}
		if (InlineMonitoring != null || !PaintRoutingButton)
		{
			return;
		}
		Point mousePosition = System.Windows.Forms.Control.MousePosition;
		Point pt = Control.PointToClient(mousePosition);
		if (e.Button != MouseButtons.Left || !ExplicitRoutingButtonBounds.Contains(pt) || !Host.AttemptToModify())
		{
			return;
		}
		if (e.Clicks == 1)
		{
			if (Host.AdviseRoutingMode == AdviseToRoutingMode.None && !OptionsHelper.AdviseAdvancedRouting)
			{
				_routingContextMenu = CreateAutoRoutingContextMenu(_routingTable.GetCollisionConnectionIds().Count());
				if (_routingContextMenu != null)
				{
					_routingContextMenu.Show(Control, Control.PointToClient(mousePosition));
				}
			}
			else if ((Host.AdviseRoutingMode == AdviseToRoutingMode.AdviseUser || (Host.AdviseRoutingMode == AdviseToRoutingMode.None && OptionsHelper.AdviseAdvancedRouting)) && Common.CheckUserForAdvancedRoutingExplicit())
			{
				DoExplictRouting();
			}
		}
		else
		{
			DoExplictRouting();
		}
	}

	public void SelectConnection(Point pointGrid)
	{
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		IEnumerable<long> connectionIds = _routingTable.GetConnectionIds(pointGrid.X, pointGrid.Y);
		if (connectionIds != null && connectionIds.Count() > 0)
		{
			Control.BeginMultiSelection();
			foreach (long item in connectionIds)
			{
				ICFCItem obj = Host.GetReducedImplementationObject(includePage: false).Find(item);
				ICFCItem5 val = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
				if (val != null && val is ICFCConnection)
				{
					GfxCell cellAt = Control.GetCellAt(GridToPixel(pointGrid));
					GfxCell cellForItem = GetCellForItem(((ICFCConnection)val).DestinationPinId);
					if (cellAt == null && cellForItem != null && !cellForItem.Selected)
					{
						cellForItem.Selected = true;
					}
				}
				if (val != null && val.IsPartOfAGroup)
				{
					SelectGroup(val.ElementGroupId);
				}
			}
			Control.EndMultiSelection();
		}
		if (!System.Windows.Forms.Control.ModifierKeys.HasFlag(Keys.Control))
		{
			_selectedUnroutableConnnections.Clear();
		}
		foreach (IUnroutableConnection unroutableConnection in _routingTable.UnroutableConnections)
		{
			if (Common.IsOnLine(unroutableConnection.StartPoint, unroutableConnection.EndPoint, pointGrid))
			{
				_selectedUnroutableConnnections.Add(unroutableConnection.ConnectionId);
				GfxCell cellAt2 = Control.GetCellAt(GridToPixel(unroutableConnection.EndPoint));
				if (cellAt2 != null && !cellAt2.Selected)
				{
					cellAt2.Selected = true;
				}
			}
		}
	}

	private void OnMouseMove(object sender, MouseEventArgs e)
	{
		//IL_02f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f6: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_02fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ff: Invalid comparison between Unknown and I4
		//IL_0331: Unknown result type (might be due to invalid IL or missing references)
		//IL_0333: Unknown result type (might be due to invalid IL or missing references)
		//IL_0379: Expected I4, but got Unknown
		//IL_016e: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_019f: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01f6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0200: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a5f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a65: Invalid comparison between Unknown and I4
		//IL_09f2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a12: Expected O, but got Unknown
		//IL_0abf: Unknown result type (might be due to invalid IL or missing references)
		//IL_0ac5: Invalid comparison between Unknown and I4
		//IL_08aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_08b0: Invalid comparison between Unknown and I4
		//IL_0b29: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b2f: Invalid comparison between Unknown and I4
		//IL_08db: Unknown result type (might be due to invalid IL or missing references)
		//IL_08e1: Invalid comparison between Unknown and I4
		//IL_0b91: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b97: Invalid comparison between Unknown and I4
		//IL_0c14: Unknown result type (might be due to invalid IL or missing references)
		//IL_0914: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c35: Unknown result type (might be due to invalid IL or missing references)
		//IL_0942: Unknown result type (might be due to invalid IL or missing references)
		//IL_0967: Unknown result type (might be due to invalid IL or missing references)
		//IL_096c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0984: Unknown result type (might be due to invalid IL or missing references)
		//IL_0989: Unknown result type (might be due to invalid IL or missing references)
		//IL_0977: Unknown result type (might be due to invalid IL or missing references)
		//IL_098f: Unknown result type (might be due to invalid IL or missing references)
		//IL_09a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0996: Unknown result type (might be due to invalid IL or missing references)
		//IL_0999: Invalid comparison between Unknown and I4
		//IL_09ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_09b1: Invalid comparison between Unknown and I4
		//IL_099b: Unknown result type (might be due to invalid IL or missing references)
		//IL_099e: Invalid comparison between Unknown and I4
		//IL_09b8: Unknown result type (might be due to invalid IL or missing references)
		//IL_09b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_09b6: Invalid comparison between Unknown and I4
		ICFCRoutingImplementationObject routingImplementationObject = Host.RoutingImplementationObject;
		Point gridPointMousePosition = GetGridPointMousePosition();
		if (InlineMonitoring == null && !ReadOnly && (e.Button == MouseButtons.None || Control.OppressRubberline))
		{
			if (routingImplementationObject != null && !_bPaintRubberline)
			{
				_lineSegment = routingImplementationObject.RoutingPaths.GetLineSegment(gridPointMousePosition);
				if (_lineSegment != null && !_lineSegment.StartPoint.IsJoint && _lineSegment.EndPoint.IsJoint)
				{
					_lineSegment = null;
				}
				else if (_lineSegment != null && _lineSegment.StartPoint.IsJoint && _lineSegment.EndPoint.IsJoint)
				{
					_lineSegment = null;
				}
				new LList<ICFCRoutingConnection>();
				if (_lineSegment != null)
				{
					foreach (long connectionId in _routingTable.GetConnectionIds(gridPointMousePosition.X, gridPointMousePosition.Y))
					{
						ICFCItem obj = ((ICFCImplementationObject)routingImplementationObject).Find(connectionId);
						ICFCItem5 val = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
						if (val != null && val.IsPartOfAGroup)
						{
							_lineSegment = null;
							_bPaintRubberline = false;
						}
					}
				}
				if (_lineSegment != null)
				{
					_bPaintRubberline = true;
					if (((Enum)_routingTable.GetPointFlags(_lineSegment.StartPoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)256))
					{
						_lineSegment.StartPoint.Flags = (PointFlags)(_lineSegment.StartPoint.Flags | 0x100);
					}
					if (((Enum)_routingTable.GetPointFlags(_lineSegment.EndPoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)256))
					{
						_lineSegment.EndPoint.Flags = (PointFlags)(_lineSegment.EndPoint.Flags | 0x100);
					}
				}
				if (e.Button == MouseButtons.XButton1)
				{
					_bPaintRubberline = true;
				}
				else if (e.Button != MouseButtons.XButton1 && _bPaintRubberline)
				{
					_bPaintRubberline = false;
					Control.Repaint();
				}
				else
				{
					_bPaintRubberline = false;
				}
			}
			else if (e.Button != MouseButtons.XButton1 && _bPaintRubberline)
			{
				_bPaintRubberline = false;
				Control.Repaint();
			}
			else if (e.Button != MouseButtons.XButton1)
			{
				_bPaintRubberline = false;
			}
		}
		if (_lineSegment != null && InlineMonitoring == null)
		{
			Control.Cursor = (((int)_lineSegment.Orientation == 0) ? Cursors.HSplit : Cursors.VSplit);
			Control.OppressRubberline = true;
		}
		else
		{
			Control.Cursor = Cursors.Default;
			Control.OppressRubberline = false;
		}
		bool flag = false;
		ItemType selectedToolBoxItem = Host.SelectedToolBoxItem;
		if ((int)selectedToolBoxItem != 0 && (int)selectedToolBoxItem != 1)
		{
			Point point = Control.PointToCanvas(new Point(e.X, e.Y));
			GfxCell cellAt = Control.GetCellAt(point);
			switch (selectedToolBoxItem - 2)
			{
			case 3:
			case 4:
			case 5:
			case 6:
			case 7:
			case 8:
			case 9:
			case 15:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point)))
				{
					flag = true;
				}
				break;
			case 1:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point) || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					flag = true;
				}
				break;
			case 2:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point) || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					flag = true;
				}
				break;
			case 10:
			case 11:
				if (cellAt != null)
				{
					flag = true;
				}
				break;
			case 12:
				if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					flag = true;
				}
				break;
			case 13:
				if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					flag = true;
				}
				break;
			}
		}
		else if (e.Button == MouseButtons.Left)
		{
			s_dndSourceHost = Host;
			s_dndBeginDragObjectGuid = Host.ObjectGuid;
		}
		if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length != 1)
		{
			flag = false;
		}
		if (_lineSegment == null)
		{
			Control.Cursor = (flag ? Cursors.Cross : Cursors.Arrow);
		}
		if (!_toolTipRectangle.IsEmpty && !_toolTipRectangle.Contains(e.X, e.Y))
		{
			_toolTip.Hide(Control);
			_toolTipRectangle = Rectangle.Empty;
		}
		_currentMousePosition = new Point(e.X, e.Y);
		_windowInFront = true;
		if ((e.Button & MouseButtons.Left) == MouseButtons.Left)
		{
			if (!(_dragLimitRect != Rectangle.Empty) || _dragLimitRect.Contains(e.X, e.Y))
			{
				return;
			}
			Point pointControl = new Point(e.X, e.Y);
			Point point2 = Control.PointToCanvas(pointControl);
			CFCCell cFCCell = Control.GetCellAt(point2) as CFCCell;
			if (cFCCell == null && Control.SelectedCells != null && Control.SelectedCells.Count == 1)
			{
				cFCCell = Control.SelectedCells[0] as CFCCell;
			}
			if (cFCCell != null && cFCCell is CFCPinCell)
			{
				Control.DoDragDrop(cFCCell, DragDropEffects.Move | DragDropEffects.Link);
				Control.EraseRubberbandLine();
				return;
			}
			LList<GfxCell> lList = new LList<GfxCell>();
			LList<long> lList2 = new LList<long>();
			LList<ItemInfo> lList3 = new LList<ItemInfo>();
			IPreCompileContext precompileContext = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
			PageArea? val2 = null;
			foreach (CFCCell selectedCell in Control.SelectedCells)
			{
				if (selectedCell.Parent == null)
				{
					CFCProxyCell cFCProxyCell = new CFCProxyCell(selectedCell);
					Point point3 = SnapToGrid(point2);
					cFCProxyCell.Bounds = new Rectangle(selectedCell.Left - point3.X, selectedCell.Top - point3.Y, selectedCell.Width, selectedCell.Height);
					lList.Add(cFCProxyCell);
					lList2.Add(cFCProxyCell.Cell.ItemId);
					if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1)
					{
						ICFCItem obj2 = Host.ImplementationObject.Find(selectedCell.ItemId);
						ICFCElement2 val3 = (ICFCElement2)(object)((obj2 is ICFCElement2) ? obj2 : null);
						if (val3 != null)
						{
							Guid guid = TypeGuidAttribute.FromObject((object)val3).Guid;
							if (val3 != null && (int)val3.PageArea == 3 && GetMarginRect(val3, (PageArea)1).Contains(selectedCell.AbsoluteBounds))
							{
								s_inOrOutputInMargin = true;
							}
							else if (val3 != null && (int)val3.PageArea == 4 && GetMarginRect(val3, (PageArea)2).Contains(selectedCell.AbsoluteBounds))
							{
								s_inOrOutputInMargin = true;
							}
							if (guid == APEnvironment.CFCInputElementTypeGuid && (int)val3.PageArea == 0)
							{
								if (Host.AttemptToModify())
								{
									val3.PageArea = (PageArea)3;
								}
							}
							else if (guid == APEnvironment.CFCOutputElementTypeGuid && (int)val3.PageArea == 0 && Host.AttemptToModify())
							{
								val3.PageArea = (PageArea)4;
							}
							PageArea val4 = (PageArea)((val3 != null) ? ((int)val3.PageArea) : 0);
							if (!val2.HasValue)
							{
								val2 = val4;
							}
							else if (val2.Value != val4)
							{
								if ((int)val2.Value == 0 && ((int)val4 == 1 || (int)val4 == 2))
								{
									return;
								}
								if ((int)val2.Value == 0 && ((int)val4 == 3 || (int)val4 == 4))
								{
									val2 = val4;
								}
							}
						}
					}
				}
				ICFCItem val5 = Host.ImplementationObject.Find(selectedCell.ItemId);
				if (precompileContext != null && val5 != null)
				{
					ItemInfo itemInfo = null;
					if (val5 is ICFCText)
					{
						itemInfo = Common.GetItemInfoForText(precompileContext, (ICFCText)val5, Host.ObjectGuid, Host.ProjectHandle);
					}
					if (itemInfo != null)
					{
						lList3.Add(itemInfo);
					}
				}
			}
			if (!val2.HasValue)
			{
				val2 = (PageArea)0;
			}
			DanglingCellsArea danglingCellsArea = Control.DanglingCellsArea;
			if (danglingCellsArea != null && (int)val2.Value == 1)
			{
				Control.DanglingCellsArea = new DanglingCellsArea(new Rectangle(0, danglingCellsArea.Rectangle.Top, danglingCellsArea.Rectangle.Left, danglingCellsArea.Rectangle.Height), mustFullyContain: false);
				s_dndSnapToX = true;
			}
			else if (danglingCellsArea != null && (int)val2.Value == 2)
			{
				Control.DanglingCellsArea = new DanglingCellsArea(new Rectangle(danglingCellsArea.Rectangle.Right, danglingCellsArea.Rectangle.Top, _pageSize.Width, danglingCellsArea.Rectangle.Height), mustFullyContain: false);
				s_dndSnapToX = true;
			}
			else if (danglingCellsArea != null && (int)val2.Value == 3)
			{
				Control.DanglingCellsArea = new DanglingCellsArea(new Rectangle(0, danglingCellsArea.Rectangle.Top, danglingCellsArea.Rectangle.Left + danglingCellsArea.Rectangle.Width, danglingCellsArea.Rectangle.Height), mustFullyContain: false);
			}
			else if (danglingCellsArea != null && (int)val2.Value == 4)
			{
				Control.DanglingCellsArea = new DanglingCellsArea(new Rectangle(danglingCellsArea.Rectangle.Right - danglingCellsArea.Rectangle.Width, danglingCellsArea.Rectangle.Top, _pageSize.Width, danglingCellsArea.Rectangle.Height), mustFullyContain: false);
			}
			DataObject dataObject = new DataObject(lList);
			if (lList3.Count > 0 && Host.OnlineState.OnlineApplication != Guid.Empty)
			{
				string data = $"{Host.OnlineState.InstancePath}.{lList3[0].LocalInstancePath}";
				dataObject.SetData("AP_EditorExpressionData", data);
			}
			Control.DoDragDrop(dataObject, DragDropEffects.Copy | DragDropEffects.Move);
			Control.SetDanglingCells(null, Point.Empty);
			if (s_dndEndDragObjectGuid != Guid.Empty && s_dndBeginDragObjectGuid != s_dndEndDragObjectGuid && Host.AttemptToModify())
			{
				Host.PerformAction((IUndoableAction)(object)new RemoveAction(Host, lList2.ToArray(), bAutoRemoveConnectedItems: true), recordForUndo: true, restoreOldSelection: false);
			}
			Control.DanglingCellsArea = danglingCellsArea;
			s_dndSnapToX = false;
		}
		else
		{
			Control.SetDanglingCells(null, Point.Empty);
		}
	}

	internal Rectangle GetMarginRect(ICFCElement2 element, PageArea area)
	{
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0098: Expected I4, but got Unknown
		Rectangle result = Rectangle.Empty;
		if (element != null)
		{
			ICFCPage owningPage = element.OwningPage;
			if (owningPage != null)
			{
				int num = ((ICFCItem)owningPage).Bounds.Width;
				if (num <= 0)
				{
					num = OptionsHelper.DefaultPageWidth;
				}
				int num2 = ((ICFCItem)owningPage).Bounds.Height;
				if (num2 <= 0)
				{
					num2 = OptionsHelper.DefaultPageHeight;
				}
				int num3 = owningPage.MarginWidth;
				if (num3 <= 0)
				{
					num3 = OptionsHelper.DefaultMarginWidth;
				}
				num *= GridSize;
				num2 *= GridSize;
				num3 *= GridSize;
				result = (int)area switch
				{
					1 => new Rectangle(0, 0, num3, num2), 
					2 => new Rectangle(num - num3, 0, num3, num2), 
					3 => new Rectangle(0, 0, num3 + (num - 2 * num3), num2), 
					4 => new Rectangle(num3, 0, num - num3, num2), 
					_ => new Rectangle(num3, 0, num - 2 * num3, num2), 
				};
			}
		}
		return result;
	}

	private void OnMouseLeave(object sender, EventArgs e)
	{
		_toolTip.Hide(Control);
		_toolTipRectangle = Rectangle.Empty;
		_currentMousePosition = Point.Empty;
		_windowInFront = false;
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (e.Control && e.KeyCode == Keys.Left)
		{
			SelectConnectedOutputPins();
		}
		else if (e.Control && e.KeyCode == Keys.Right)
		{
			SelectConnectedInputPins();
		}
		switch (e.KeyCode)
		{
		case Keys.Left:
		case Keys.Up:
		case Keys.Right:
		case Keys.Down:
			if (e.Shift)
			{
				if (!Host.AttemptToModify())
				{
					break;
				}
				Point offset;
				switch (e.KeyCode)
				{
				default:
					return;
				case Keys.Left:
					offset = new Point(-1, 0);
					break;
				case Keys.Right:
					offset = new Point(1, 0);
					break;
				case Keys.Up:
					offset = new Point(0, -1);
					break;
				case Keys.Down:
					offset = new Point(0, 1);
					break;
				}
				Rectangle rectangle = Rectangle.Empty;
				LList<long> lList = new LList<long>();
				foreach (GfxCell selectedCell in Control.SelectedCells)
				{
					if (selectedCell is CFCBasicElementCell)
					{
						rectangle = ((!(rectangle == Rectangle.Empty)) ? Rectangle.Union(rectangle, selectedCell.AbsoluteBounds) : selectedCell.AbsoluteBounds);
						lList.Add(((CFCBasicElementCell)selectedCell).ItemId);
					}
				}
				rectangle.X += offset.X * GridSize;
				rectangle.Y += offset.Y * GridSize;
				if (rectangle.Left > 0 && rectangle.Top > 0)
				{
					OnMoved(sender, new CFCItemsMovedEventArgs(lList.ToArray(), offset));
					Control.EnsureVisible(rectangle);
				}
			}
			else if (!e.Alt && !e.Control)
			{
				GfxCell cell = ((Control.SelectedCells.Count > 0) ? Control.SelectedCells[0] : null);
				GfxCell gfxCell = null;
				switch (e.KeyCode)
				{
				case Keys.Left:
					gfxCell = Control.GetSelectableLeftNeighborCell(cell);
					break;
				case Keys.Up:
					gfxCell = Control.GetSelectableTopNeighborCell(cell);
					break;
				case Keys.Right:
					gfxCell = Control.GetSelectableRightNeighborCell(cell);
					break;
				case Keys.Down:
					gfxCell = Control.GetSelectableBottomNeighborCell(cell);
					break;
				}
				if (gfxCell != null)
				{
					DeselectAll();
					gfxCell.Selected = true;
					Control.EnsureVisible(gfxCell);
				}
			}
			break;
		}
	}

	private void OnKeyPress(object sender, KeyPressEventArgs e)
	{
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Expected O, but got Unknown
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Expected O, but got Unknown
		if (!Host.AttemptToModify() || e.KeyChar == '\u001b')
		{
			return;
		}
		ICFCPin val = null;
		ICFCText val2 = null;
		long[] selectedItems = SelectedItems;
		foreach (long num in selectedItems)
		{
			ICFCItem val3 = Host.ImplementationObject.Find(num);
			Debug.Assert(val3 != null);
			if (val3 is ICFCText)
			{
				if (val2 != null)
				{
					return;
				}
				val2 = (ICFCText)val3;
			}
			if (val3 is ICFCPin)
			{
				if (val != null)
				{
					return;
				}
				val = (ICFCPin)val3;
			}
		}
		if (val2 != null && val2.Modifiable)
		{
			CFCTextCell obj = GetCellForItem(((ICFCItem)val2).Id) as CFCTextCell;
			Debug.Assert(obj != null);
			obj.BeginEdit(e.KeyChar);
		}
		else if (val != null)
		{
			ConnectOnType(val, e.KeyChar, null);
		}
	}

	private void ConnectOnType(ICFCPin selectedPin, char? key, string stText)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected I4, but got Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Expected O, but got Unknown
		//IL_03d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_03e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_03f8: Unknown result type (might be due to invalid IL or missing references)
		int value = Control.VerticalScroll.Value;
		int value2 = Control.HorizontalScroll.Value;
		ICFCElement val = null;
		ICFCText primaryText = null;
		PinDirection direction = selectedPin.Direction;
		switch ((int)direction)
		{
		case 0:
		case 2:
			foreach (ICFCItem item in (IEnumerable)Host.ImplementationObject.Items)
			{
				ICFCItem val4 = item;
				if (val4 is ICFCConnection && ((ICFCConnection)val4).DestinationPin == selectedPin)
				{
					return;
				}
			}
			try
			{
				BeginUpdate(structuralChanges: true);
				Host.BeginCompoundAction();
				GfxCell cellForItem2 = GetCellForItem(((ICFCItem)selectedPin).Id);
				Debug.Assert(cellForItem2 != null);
				Point pointCanvas2 = new Point(Math.Max(0, cellForItem2.AbsoluteBounds.Left - 5 * GridSize), cellForItem2.AbsoluteBounds.Top);
				Point pointControl2 = Control.PointToControl(pointCanvas2);
				long? num2 = InsertNewObject((ItemType)3, pointControl2, out primaryText, stText);
				if (num2.HasValue)
				{
					ICFCItem obj3 = Host.ImplementationObject.Find(num2.Value);
					val = (ICFCElement)(object)((obj3 is ICFCElement) ? obj3 : null);
					Debug.Assert(val != null);
					Debug.Assert(val.Outputs.Count == 1);
					ICFCItem obj4 = val.Outputs[0];
					ICFCPin val5 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
					Debug.Assert(val5 != null);
					ICFCConnection val6 = APEnvironment.CreateCFCConnection();
					Debug.Assert(val6 != null);
					val6.SourcePin = val5;
					val6.DestinationPin = selectedPin;
					Invalidate(((ICFCItem)selectedPin).Id, bInclConnections: false);
					Invalidate(((ICFCItem)val5).Id, bInclConnections: false);
					Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val6, -1, bAlwaysAssignNewIds: false, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
				}
			}
			finally
			{
				Host.EndCompoundAction();
				EndUpdate(structuralChanges: true);
			}
			break;
		case 1:
			try
			{
				BeginUpdate(structuralChanges: true);
				Host.BeginCompoundAction();
				GfxCell cellForItem = GetCellForItem(((ICFCItem)selectedPin).Id);
				Debug.Assert(cellForItem != null);
				Point pointCanvas = new Point(cellForItem.AbsoluteBounds.Right + 2 * GridSize, cellForItem.AbsoluteBounds.Top);
				Point pointControl = Control.PointToControl(pointCanvas);
				long? num = InsertNewObject((ItemType)4, pointControl, out primaryText, stText);
				if (num.HasValue)
				{
					ICFCItem obj = Host.ImplementationObject.Find(num.Value);
					val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
					Debug.Assert(val != null);
					Debug.Assert(val.Inputs.Count == 1);
					ICFCItem obj2 = val.Inputs[0];
					ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
					Debug.Assert(val2 != null);
					ICFCConnection val3 = APEnvironment.CreateCFCConnection();
					Debug.Assert(val3 != null);
					val3.SourcePin = selectedPin;
					val3.DestinationPin = val2;
					Invalidate(((ICFCItem)selectedPin).Id, bInclConnections: false);
					Invalidate(((ICFCItem)val2).Id, bInclConnections: false);
					Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val3, -1, bAlwaysAssignNewIds: false, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
				}
			}
			finally
			{
				Host.EndCompoundAction();
				Control.HorizontalScroll.Value = value2;
				Control.VerticalScroll.Value = value;
				EndUpdate(structuralChanges: true);
			}
			break;
		}
		if (val != null)
		{
			BeginUpdate(structuralChanges: false);
			if (((ICFCItem)selectedPin).OwningList.Owner is ICFCItem5 && ((ICFCItem5)((ICFCItem)selectedPin).OwningList.Owner).IsPartOfAGroup && val is ICFCItem5)
			{
				((ICFCItem5)val).ElementGroupId = ((ICFCItem5)((ICFCItem)selectedPin).OwningList.Owner).ElementGroupId;
			}
			GfxCell cellForItem3 = GetCellForItem(((ICFCItem)val).Id);
			Debug.Assert(cellForItem3 != null);
			cellForItem3.Selected = true;
			cellForItem3.Focus();
			Control.EnsureVisible(cellForItem3);
			EndUpdate(structuralChanges: false);
		}
		if (primaryText == null || !key.HasValue)
		{
			return;
		}
		CFCTextCell cFCTextCell = GetCellForItem(((ICFCItem)primaryText).Id) as CFCTextCell;
		Debug.Assert(cFCTextCell != null);
		if (cFCTextCell is CFCSynEdTextCell)
		{
			if (key.Value == ' ')
			{
				((CFCSynEdTextCell)cFCTextCell).BeginEdit();
			}
			else
			{
				((CFCSynEdTextCell)cFCTextCell).BeginEdit(key.Value);
			}
		}
		else
		{
			cFCTextCell.BeginEdit(key.Value);
		}
	}

	private void OnDragDrop(object sender, DragEventArgs e)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Invalid comparison between Unknown and I4
		//IL_0129: Unknown result type (might be due to invalid IL or missing references)
		//IL_012c: Invalid comparison between Unknown and I4
		//IL_016e: Unknown result type (might be due to invalid IL or missing references)
		//IL_05db: Unknown result type (might be due to invalid IL or missing references)
		//IL_05e1: Invalid comparison between Unknown and I4
		//IL_0778: Unknown result type (might be due to invalid IL or missing references)
		//IL_077e: Invalid comparison between Unknown and I4
		//IL_061e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0627: Unknown result type (might be due to invalid IL or missing references)
		//IL_062d: Invalid comparison between Unknown and I4
		//IL_03bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_03c2: Invalid comparison between Unknown and I4
		//IL_03c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0425: Unknown result type (might be due to invalid IL or missing references)
		//IL_042b: Invalid comparison between Unknown and I4
		//IL_0891: Unknown result type (might be due to invalid IL or missing references)
		//IL_0898: Invalid comparison between Unknown and I4
		if (!Host.AttemptToModify())
		{
			return;
		}
		Point p = new Point(e.X, e.Y);
		Point pointControl = Control.PointToClient(p);
		Point point = Control.PointToCanvas(pointControl);
		point = SnapToGrid(point);
		ItemType val = Host.ToolBoxItemFromDataObject(e.Data);
		if ((int)val != 0)
		{
			if ((int)val == 16)
			{
				ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
				ICFCRoutingImplementationObject val2 = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
				if (val2 != null)
				{
					if (val2 != null && val2.RoutingPaths.Count == 0)
					{
						APEnvironment.MessageService.Information(Strings.FillTheRoutingTableFirst_Text, "CFCEditorInfoToFillRoutingTableFirstTime", (object[])null);
					}
					else
					{
						Point pointGrid = PixelToGrid(point);
						IEnumerable<long> connectionIds = _routingTable.GetConnectionIds(pointGrid.X, pointGrid.Y);
						if (connectionIds.Count() > 0 && !_routingTable.IsJoint(pointGrid.X, pointGrid.Y))
						{
							Host.PerformAction((IUndoableAction)(object)new CreateControlpointAction(Host, val2, connectionIds, pointGrid), recordForUndo: true, restoreOldSelection: false);
							SelectConnection(pointGrid);
						}
					}
				}
			}
			else
			{
				long? num = null;
				ICFCText primaryText;
				if ((int)val == 17)
				{
					string format = e.Data.GetFormats().GetValue(0).ToString();
					object data = e.Data.GetData(format);
					ICFCCustomToolBoxItem val3 = (ICFCCustomToolBoxItem)((data is ICFCCustomToolBoxItem) ? data : null);
					if (val3 != null)
					{
						num = InsertNewCustomObject(val3, pointControl, out primaryText);
					}
				}
				else
				{
					num = InsertNewObject(val, pointControl, out primaryText);
				}
				if (num.HasValue)
				{
					SelectAndFocusNewlyInsertedId(num.Value);
				}
			}
			Host.SelectPointerTool();
		}
		else if (e.Data.GetDataPresent(typeof(LList<GfxCell>)) && e.Effect == DragDropEffects.Move)
		{
			LList<GfxCell> lList = (LList<GfxCell>)e.Data.GetData(typeof(LList<GfxCell>));
			Debug.Assert(lList != null);
			Point offset = new Point((lList[0].Left + point.X - ((CFCProxyCell)lList[0]).Cell.Left) / GridSize, (lList[0].Top + point.Y - ((CFCProxyCell)lList[0]).Cell.Top) / GridSize);
			if (s_dndSnapToX)
			{
				offset.X = 0;
			}
			long[] itemIds = Array.ConvertAll(lList.ToArray(), (GfxCell cell) => ((CFCProxyCell)cell).Cell.ItemId);
			s_dndEndDragObjectGuid = Host.ObjectGuid;
			CFCItemsMovedEventArgs e2 = new CFCItemsMovedEventArgs(s_dndBeginDragObjectGuid, s_dndEndDragObjectGuid, itemIds, offset);
			OnMoved(this, e2);
		}
		else if (e.Data.GetDataPresent(typeof(CFCPinCell)) && e.Effect == DragDropEffects.Move)
		{
			ICFCPin val4 = null;
			CFCPinCell cFCPinCell = (CFCPinCell)e.Data.GetData(typeof(CFCPinCell));
			Debug.Assert(cFCPinCell != null);
			ICFCItem obj = Host.ImplementationObject.Find(cFCPinCell.ItemId);
			ICFCPin val5 = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			Debug.Assert(val5 != null);
			CFCCell cFCCell = Control.GetCellAt(point) as CFCCell;
			ICFCPin val6 = null;
			List<Tuple<ICFCPin, ICFCPin>> list = new List<Tuple<ICFCPin, ICFCPin>>();
			if (cFCCell is CFCPinCell)
			{
				ICFCItem obj2 = Host.ImplementationObject.Find(cFCCell.ItemId);
				val6 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
			}
			if (val6 == null)
			{
				return;
			}
			Host.BeginCompoundAction();
			foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(Host.ImplementationObject, val5))
			{
				if (((int)val5.Direction == 2 || (int)val5.Direction == 0) && associatedConnection.DestinationPinId == ((ICFCItem)val5).Id)
				{
					val4 = associatedConnection.SourcePin;
					list.Add(new Tuple<ICFCPin, ICFCPin>(val4, val6));
					Host.PerformAction((IUndoableAction)(object)new RemoveAction(Host, new long[1] { ((ICFCItem)associatedConnection).Id }, bAutoRemoveConnectedItems: true), recordForUndo: true, restoreOldSelection: true);
					break;
				}
				if ((int)val5.Direction == 1 && associatedConnection.SourcePinId == ((ICFCItem)val5).Id)
				{
					val4 = val6;
					list.Add(new Tuple<ICFCPin, ICFCPin>(val4, associatedConnection.DestinationPin));
					Host.PerformAction((IUndoableAction)(object)new RemoveAction(Host, new long[1] { ((ICFCItem)associatedConnection).Id }, bAutoRemoveConnectedItems: true), recordForUndo: true, restoreOldSelection: true);
				}
			}
			foreach (Tuple<ICFCPin, ICFCPin> item in list)
			{
				CFCConnectedEventArgs e3 = new CFCConnectedEventArgs(item.Item1, item.Item2);
				OnConnected(this, e3);
			}
			Host.EndCompoundAction();
		}
		else if (e.Data.GetDataPresent(typeof(CFCPinCell)) && e.Effect == DragDropEffects.Link)
		{
			CFCPinCell cFCPinCell2 = (CFCPinCell)e.Data.GetData(typeof(CFCPinCell));
			Debug.Assert(cFCPinCell2 != null);
			ICFCItem obj3 = Host.ImplementationObject.Find(cFCPinCell2.ItemId);
			ICFCPin val7 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
			Debug.Assert(val7 != null);
			CFCCell cFCCell2 = Control.GetCellAt(point) as CFCCell;
			ICFCPin val8 = null;
			if (cFCCell2 is CFCPinCell)
			{
				ICFCItem obj4 = Host.ImplementationObject.Find(cFCCell2.ItemId);
				val8 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
			}
			else if (cFCCell2 is CFCBasicElementCell)
			{
				ICFCItem obj5 = Host.ImplementationObject.Find(cFCCell2.ItemId);
				ICFCElement val9 = (ICFCElement)(object)((obj5 is ICFCElement) ? obj5 : null);
				Debug.Assert(val9 != null);
				val8 = (((int)val7.Direction != 1) ? Common.GetFreeOutput(Host.ImplementationObject, val9) : Common.GetFreeInput(Host.ImplementationObject, val9));
			}
			else if (cFCCell2 == null)
			{
				if ((int)val7.Direction == 0 || (int)val7.Direction == 2)
				{
					Point point2 = Control.PointToCanvas(pointControl);
					point2 = SnapToGrid(point2);
					point2.X = GridSize;
					point2 = Control.PointToControl(point2);
					ICFCText primaryText2;
					long? num2 = InsertNewObject((ItemType)15, point2, out primaryText2);
					Debug.Assert(num2.HasValue);
					ICFCItem obj6 = Host.ImplementationObject.Find(num2.Value);
					ICFCItem obj7 = ((obj6 is ICFCElement2) ? obj6 : null);
					Debug.Assert(obj7 != null);
					((ICFCElement2)obj7).PageArea = (PageArea)1;
					ICFCItem obj8 = ((ICFCElement)obj7).Outputs[0];
					val8 = (ICFCPin)(object)((obj8 is ICFCPin) ? obj8 : null);
				}
				else
				{
					Point point3 = Control.PointToCanvas(pointControl);
					point3 = SnapToGrid(point3);
					point3.X = _pageSize.Width - _pageMarginWidth + GridSize;
					point3 = Control.PointToControl(point3);
					ICFCText primaryText3;
					long? num3 = InsertNewObject((ItemType)14, point3, out primaryText3);
					Debug.Assert(num3.HasValue);
					ICFCItem obj9 = Host.ImplementationObject.Find(num3.Value);
					ICFCItem obj10 = ((obj9 is ICFCElement2) ? obj9 : null);
					Debug.Assert(obj10 != null);
					((ICFCElement2)obj10).PageArea = (PageArea)2;
					ICFCItem obj11 = ((ICFCElement)obj10).Inputs[0];
					val8 = (ICFCPin)(object)((obj11 is ICFCPin) ? obj11 : null);
				}
			}
			Debug.Assert(val8 != null);
			CFCConnectedEventArgs e4 = (((int)val7.Direction != 1) ? new CFCConnectedEventArgs(val8, val7) : new CFCConnectedEventArgs(val7, val8));
			OnConnected(this, e4);
		}
		else
		{
			if (!e.Data.GetDataPresent(typeof(string)) || e.Effect != DragDropEffects.Copy)
			{
				return;
			}
			string text = ((string)e.Data.GetData(typeof(string))).Trim();
			if (string.IsNullOrEmpty(text))
			{
				return;
			}
			int num4 = text.IndexOf("\r\n");
			if (num4 != -1)
			{
				text = text.Substring(0, num4);
			}
			CFCCell cFCCell3 = Control.GetCellAt(point) as CFCCell;
			IType type;
			string variableToDeclare = Common.GetVariableToDeclare(text, out type);
			if (!string.IsNullOrEmpty(variableToDeclare) && type != null)
			{
				if (cFCCell3 is CFCPinCell)
				{
					ICFCItem obj12 = Host.ImplementationObject.Find(cFCCell3.ItemId);
					ICFCPin val10 = (ICFCPin)(object)((obj12 is ICFCPin) ? obj12 : null);
					if (val10 != null)
					{
						ConnectOnType(val10, null, variableToDeclare);
					}
				}
				else
				{
					if (type == null || (int)type.Class != 28 || cFCCell3 != null)
					{
						return;
					}
					try
					{
						Control.BeginUpdate();
						Host.BeginCompoundAction();
						ICFCText primaryText4;
						long? num5 = InsertNewObject((ItemType)5, pointControl, out primaryText4);
						if (num5.HasValue)
						{
							ICFCItem obj13 = Host.ImplementationObject.Find(num5.Value);
							ICFCElement val11 = (ICFCElement)(object)((obj13 is ICFCElement) ? obj13 : null);
							ICFCItem obj14 = val11.Texts[val11.Texts.Count - 1];
							((ICFCText)((obj14 is ICFCText) ? obj14 : null)).Modifiable = true;
							ICFCItem obj15 = val11.Texts[val11.Texts.Count - 1];
							((ICFCText)((obj15 is ICFCText) ? obj15 : null)).Text = variableToDeclare;
							ICFCItem obj16 = val11.Texts[val11.Texts.Count - 2];
							((ICFCText)((obj16 is ICFCText) ? obj16 : null)).Modifiable = true;
							ICFCItem obj17 = val11.Texts[val11.Texts.Count - 2];
							((ICFCText)((obj17 is ICFCText) ? obj17 : null)).Text = ((object)type).ToString();
							HandleBoxTypeChanged(((ICFCItem)val11).Id);
							SelectAndFocusNewlyInsertedId(((ICFCItem)val11).Id);
						}
						return;
					}
					finally
					{
						Host.EndCompoundAction();
						Control.EndUpdate();
					}
				}
				return;
			}
			IScanner val12 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
			IParser obj18 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val12);
			IParser2 val13 = (IParser2)(object)((obj18 is IParser2) ? obj18 : null);
			if (val13 == null)
			{
				return;
			}
			IExpression val14 = val13.ParseExpression();
			if (val14 == null || (!(val14 is IVariableExpression) && !(val14 is ICompoAccessExpression) && !(val14 is IIndexAccessExpression)))
			{
				return;
			}
			text = ((IExprement)val14).ToString();
			ICFCText val15 = null;
			if (cFCCell3 is CFCPinCell)
			{
				ICFCItem obj19 = Host.ImplementationObject.Find(cFCCell3.ItemId);
				ICFCPin val16 = (ICFCPin)(object)((obj19 is ICFCPin) ? obj19 : null);
				if (val16 != null)
				{
					ConnectOnType(val16, null, variableToDeclare);
				}
			}
			else if (cFCCell3 is CFCSynEdTextCell)
			{
				CFCSynEdTextCell cFCSynEdTextCell = cFCCell3 as CFCSynEdTextCell;
				if (cFCSynEdTextCell.Parent is CFCInputElementCell || cFCSynEdTextCell.Parent is CFCOutputElementCell)
				{
					ICFCItem obj20 = Host.ImplementationObject.Find(cFCSynEdTextCell.ItemId);
					val15 = (ICFCText)(object)((obj20 is ICFCText) ? obj20 : null);
				}
			}
			else if (cFCCell3 is CFCInputElementCell || cFCCell3 is CFCOutputElementCell)
			{
				ICFCItem obj21 = Host.ImplementationObject.Find(cFCCell3.ItemId);
				ICFCItemList texts = ((ICFCElement)((obj21 is ICFCElement) ? obj21 : null)).Texts;
				if (texts.Count > 0)
				{
					ICFCItem obj22 = texts[0];
					val15 = (ICFCText)(object)((obj22 is ICFCText) ? obj22 : null);
				}
			}
			if (val15 != null)
			{
				Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, ((ICFCItem)val15).Id, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
			}
		}
	}

	private void OnDragEnter(object sender, DragEventArgs e)
	{
		SetDragDropEffects(e);
	}

	private void OnDragOver(object sender, DragEventArgs e)
	{
		SetDragDropEffects(e);
	}

	private void OnScroll(object sender, ScrollEventArgs e)
	{
		AdjustMonitoringArea();
	}

	private void OnSizeChanged(object sender, EventArgs e)
	{
		AdjustMonitoringArea();
	}

	private void AdjustMonitoringArea()
	{
		if (InlineMonitoring != null)
		{
			Rectangle monitoringArea = new Rectangle(-Control.DisplayRectangle.X / (int)((float)GridSize * Control.ZoomFactor) - 1, -Control.DisplayRectangle.Y / (int)((float)GridSize * Control.ZoomFactor) - 1, Control.Width / (int)((float)GridSize * Control.ZoomFactor) + 2, Control.Height / (int)((float)GridSize * Control.ZoomFactor) + 2);
			InlineMonitoring.SetMonitoringArea(monitoringArea);
			Control.Invalidate();
		}
	}

	private void OnMoved(object sender, CFCItemsMovedEventArgs e)
	{
		//IL_0750: Unknown result type (might be due to invalid IL or missing references)
		//IL_0756: Invalid comparison between Unknown and I4
		//IL_0901: Unknown result type (might be due to invalid IL or missing references)
		//IL_0907: Invalid comparison between Unknown and I4
		//IL_07dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_07e3: Invalid comparison between Unknown and I4
		//IL_009d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Expected O, but got Unknown
		//IL_027e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0284: Expected O, but got Unknown
		//IL_03d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_03df: Expected O, but got Unknown
		long[] itemIds;
		if (e.GuidSourceObj != e.GuidDestObj)
		{
			IHost host = Host;
			IHost host2 = s_dndSourceHost;
			ICFCImplementationObject implementationObjectFromEditor = host.GetImplementationObjectFromEditor((IEditor)((host2 is IEditor) ? host2 : null));
			ICFCItem[] array = (ICFCItem[])(object)new ICFCItem[e.ItemIds.Length];
			Control.Focus();
			try
			{
				LList<ICFCConnection> lList = new LList<ICFCConnection>();
				for (int i = 0; i < e.ItemIds.Length; i++)
				{
					ICFCItem val = implementationObjectFromEditor.Find(e.ItemIds[i]);
					Debug.Assert(val != null);
					if (val is ICFCElement)
					{
						ICFCElement val2 = (ICFCElement)(object)((val is ICFCElement) ? val : null);
						foreach (ICFCItem item2 in (IEnumerable)implementationObjectFromEditor.Items)
						{
							object obj = (object)item2;
							ICFCConnection val3 = (ICFCConnection)((obj is ICFCConnection) ? obj : null);
							if (val3 == null)
							{
								continue;
							}
							Debug.Assert(val3.SourcePin != null);
							Debug.Assert(val3.DestinationPin != null);
							bool flag = false;
							if (((ICFCItem)val3.SourcePin).OwningList == val2.Outputs || ((ICFCItem)val3.SourcePin).OwningList == val2.Inputs)
							{
								itemIds = e.ItemIds;
								foreach (long num in itemIds)
								{
									ICFCItem val4 = implementationObjectFromEditor.Find(num);
									if (val4 is ICFCElement)
									{
										ICFCElement val5 = (ICFCElement)(object)((val4 is ICFCElement) ? val4 : null);
										if (((ICFCItem)val3.DestinationPin).OwningList == val5.Outputs || ((ICFCItem)val3.DestinationPin).OwningList == val5.Inputs)
										{
											flag = true;
											break;
										}
									}
								}
							}
							else if (((ICFCItem)val3.DestinationPin).OwningList == val2.Outputs || ((ICFCItem)val3.DestinationPin).OwningList == val2.Inputs)
							{
								itemIds = e.ItemIds;
								foreach (long num2 in itemIds)
								{
									ICFCItem val6 = implementationObjectFromEditor.Find(num2);
									if (val6 is ICFCElement)
									{
										ICFCElement val7 = (ICFCElement)(object)((val6 is ICFCElement) ? val6 : null);
										if (((ICFCItem)val3.SourcePin).OwningList == val7.Outputs || ((ICFCItem)val3.SourcePin).OwningList == val7.Inputs)
										{
											flag = true;
											break;
										}
									}
								}
							}
							if (flag)
							{
								ICloneable cloneable = (ICloneable)val3;
								if (!lList.Contains((ICFCConnection)((cloneable is ICFCConnection) ? cloneable : null)))
								{
									object obj2 = cloneable.Clone();
									lList.Add((ICFCConnection)((obj2 is ICFCConnection) ? obj2 : null));
								}
							}
						}
					}
					else if (val is ICFCPin)
					{
						ICFCPin val8 = (ICFCPin)(object)((val is ICFCPin) ? val : null);
						foreach (ICFCItem item3 in (IEnumerable)implementationObjectFromEditor.Items)
						{
							object obj3 = (object)item3;
							ICFCConnection val9 = (ICFCConnection)((obj3 is ICFCConnection) ? obj3 : null);
							if (val9 != null && (val9.SourcePin == val8 || val9.DestinationPin == val8))
							{
								ICloneable cloneable2 = (ICloneable)val9;
								object obj4 = cloneable2.Clone();
								lList.Add((ICFCConnection)((obj4 is ICFCConnection) ? obj4 : null));
							}
						}
					}
					ICloneable cloneable3 = (ICloneable)val;
					ref ICFCItem reference = ref array[i];
					object obj5 = cloneable3.Clone();
					reference = (ICFCItem)((obj5 is ICFCItem) ? obj5 : null);
				}
				BeginUpdate(structuralChanges: true);
				Host.BeginCompoundAction();
				if (Host.AttemptToModify())
				{
					LDictionary<long, long> lDictionary = new LDictionary<long, long>();
					ICFCItem[] array2 = array;
					foreach (ICFCItem val10 in array2)
					{
						val10.Bounds = new Rectangle(val10.Bounds.X + e.Offset.X, val10.Bounds.Y + e.Offset.Y, val10.Bounds.Width, val10.Bounds.Height);
					}
					array2 = array;
					foreach (ICFCItem val11 in array2)
					{
						if (!(val11 is ICFCElement))
						{
							continue;
						}
						ICFCElement val12 = (ICFCElement)val11;
						long[] array3 = new long[val12.Inputs.Count + val12.Outputs.Count];
						for (int k = 0; k < val12.Inputs.Count; k++)
						{
							array3[k] = val12.Inputs[k].Id;
						}
						for (int l = 0; l < val12.Outputs.Count; l++)
						{
							array3[l + val12.Inputs.Count] = val12.Outputs[l].Id;
						}
						Host.PerformAction((IUndoableAction)(object)new TopologicalInsertAction(Host, (ICFCItem)(object)val12, alwaysAssignNewIds: true), recordForUndo: true, restoreOldSelection: false);
						for (int m = 0; m < val12.Inputs.Count; m++)
						{
							if (val12.Inputs[m].Id != array3[m])
							{
								lDictionary[array3[m]] = val12.Inputs[m].Id;
							}
						}
						for (int n = 0; n < val12.Outputs.Count; n++)
						{
							if (val12.Outputs[n].Id != array3[n + val12.Inputs.Count])
							{
								lDictionary[array3[n + val12.Inputs.Count]] = val12.Outputs[n].Id;
							}
						}
					}
					foreach (ICFCConnection item4 in lList)
					{
						long sourcePinId = item4.SourcePinId;
						long destinationPinId = item4.DestinationPinId;
						long num3 = (lDictionary.ContainsKey(sourcePinId) ? lDictionary[sourcePinId] : sourcePinId);
						long num4 = (lDictionary.ContainsKey(destinationPinId) ? lDictionary[destinationPinId] : destinationPinId);
						ICFCItem obj6 = Host.ImplementationObject.Find(num3);
						ICFCPin val13 = (ICFCPin)(object)((obj6 is ICFCPin) ? obj6 : null);
						ICFCItem obj7 = Host.ImplementationObject.Find(num4);
						ICFCPin val14 = (ICFCPin)(object)((obj7 is ICFCPin) ? obj7 : null);
						Debug.Assert(val13 != null);
						Debug.Assert(val14 != null);
						item4.SourcePin = val13;
						item4.DestinationPin = val14;
						Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)item4, -1, bAlwaysAssignNewIds: true, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
					}
				}
			}
			finally
			{
				Host.EndCompoundAction();
				EndUpdate(structuralChanges: true);
			}
			Control.SetDanglingCells(null, Point.Empty);
			DeselectAll();
			if (array != null)
			{
				long[] array4 = new long[array.Length];
				for (int num5 = 0; num5 < array.Length; num5++)
				{
					array4[num5] = array[num5].Id;
				}
				Select(array4, bEnsureVisible: true);
			}
		}
		else
		{
			Host.PerformAction((IUndoableAction)(object)new MoveAction(Host, e.ItemIds, e.Offset), recordForUndo: true, restoreOldSelection: false);
		}
		if (Host.AttemptToModify())
		{
			itemIds = e.ItemIds;
			foreach (long num6 in itemIds)
			{
				ICFCItem obj8 = Host.ImplementationObject.Find(num6);
				ICFCElement2 val15 = (ICFCElement2)(object)((obj8 is ICFCElement2) ? obj8 : null);
				if (val15 != null)
				{
					GfxCell cellForItem = GetCellForItem(((ICFCItem)val15).Id);
					if ((int)val15.PageArea == 3 && GetMarginRect(val15, (PageArea)1).IntersectsWith(cellForItem.AbsoluteBounds))
					{
						((ICFCItem)val15).Bounds = new Rectangle(1, ((ICFCItem)val15).Bounds.Y, ((ICFCItem)val15).Bounds.Width, ((ICFCItem)val15).Bounds.Height);
						s_dndSnapToX = true;
						ICFCImplementationObject implementationObject = Host.ImplementationObject;
						Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)(object)((implementationObject is ICFCRoutingImplementationObject) ? implementationObject : null), (ICFCElement)(object)val15);
						Validate();
					}
					else if ((int)val15.PageArea == 4 && GetMarginRect(val15, (PageArea)2).IntersectsWith(cellForItem.AbsoluteBounds))
					{
						((ICFCItem)val15).Bounds = new Rectangle((_pageSize.Width - _pageMarginWidth) / GridSize + 1, ((ICFCItem)val15).Bounds.Y, ((ICFCItem)val15).Bounds.Width, ((ICFCItem)val15).Bounds.Height);
						s_dndSnapToX = true;
						ICFCImplementationObject implementationObject2 = Host.ImplementationObject;
						Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)(object)((implementationObject2 is ICFCRoutingImplementationObject) ? implementationObject2 : null), (ICFCElement)(object)val15);
						Validate();
					}
				}
			}
		}
		bool flag2 = false;
		if (!Host.AttemptToModify())
		{
			return;
		}
		AutoConnectVisitor autoConnectVisitor = new AutoConnectVisitor(this);
		Host.GetReducedImplementationObject(includePage: false).Accept((ICFCItemVisitor)(object)autoConnectVisitor);
		ICFCConnection[] autoConnections = autoConnectVisitor.AutoConnections;
		if (autoConnections != null && autoConnections.Length != 0)
		{
			switch (OptionsHelper.AutoConnect)
			{
			case 0:
				if ((int)APEnvironment.MessageService.Prompt(Strings.PromptAutoConnect, (PromptChoice)2, (PromptResult)2, "CFCEditorAutoConnectPrompt", (object[])null) == 2)
				{
					flag2 = true;
					OptionsHelper.AutoConnect = 1;
				}
				else
				{
					flag2 = false;
					OptionsHelper.AutoConnect = 2;
				}
				break;
			default:
				flag2 = true;
				break;
			case 2:
			{
				Host.GetReducedImplementationObject(includePage: false);
				ICFCConnection[] array5 = autoConnections;
				foreach (ICFCConnection val16 in array5)
				{
					CFCPinCell cFCPinCell = null;
					if (GetCellForItem(val16.SourcePinId) is CFCPinCell cFCPinCell2)
					{
						cFCPinCell2.PretendsToBeConnected = true;
					}
					if (GetCellForItem(val16.DestinationPinId) is CFCPinCell cFCPinCell3)
					{
						cFCPinCell3.PretendsToBeConnected = true;
					}
				}
				flag2 = false;
				break;
			}
			}
			if (!flag2)
			{
				return;
			}
			try
			{
				Host.BeginCompoundAction();
				ICFCConnection[] array5 = autoConnections;
				foreach (ICFCConnection item in array5)
				{
					Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)item, -1, bAlwaysAssignNewIds: false, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), recordForUndo: true, restoreOldSelection: false);
				}
				return;
			}
			finally
			{
				Host.EndCompoundAction();
			}
		}
		itemIds = e.ItemIds;
		foreach (long num7 in itemIds)
		{
			Host.GetReducedImplementationObject(includePage: false).Find(num7);
		}
	}

	private GfxCell MyNeighborCellHandler(GfxCell cell, GfxDirection direction, bool bAlternative)
	{
		if (cell != null && cell is CFCCell)
		{
			return ((CFCCell)cell).GetNeighborCell(direction, bAlternative);
		}
		return null;
	}

	private void SelectAndFocusNewlyInsertedId(long id)
	{
		DeselectAll();
		Select(id, bEnsureVisible: false);
		Control.Focus();
	}

	public void Dispose()
	{
		//IL_01f2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fc: Expected O, but got Unknown
		//IL_0219: Unknown result type (might be due to invalid IL or missing references)
		//IL_0223: Expected O, but got Unknown
		//IL_022f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0239: Expected O, but got Unknown
		//IL_0245: Unknown result type (might be due to invalid IL or missing references)
		//IL_024f: Expected O, but got Unknown
		//IL_028e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0298: Expected O, but got Unknown
		//IL_0262: Unknown result type (might be due to invalid IL or missing references)
		//IL_026c: Expected O, but got Unknown
		//IL_0278: Unknown result type (might be due to invalid IL or missing references)
		//IL_0282: Expected O, but got Unknown
		if (InlineMonitoring != null)
		{
			InlineMonitoring.Dispose();
			InlineMonitoring = null;
		}
		if (Control != null)
		{
			Control.AdditionalPaint -= OnAdditionalPaint;
			Control.AdditionalPaintBelow -= OnAdditionalPaintBelow;
			Control.SelectionChanged -= OnSelectionChanged;
			Control.MouseDown -= OnMouseDown;
			Control.MouseUp -= OnMouseUp;
			Control.MouseMove -= OnMouseMove;
			Control.MouseLeave -= OnMouseLeave;
			Control.KeyDown -= OnKeyDown;
			Control.KeyPress -= OnKeyPress;
			Control.DragDrop -= OnDragDrop;
			Control.NeighborCellHandler = null;
			Control.DragEnter -= OnDragEnter;
			Control.DragOver -= OnDragOver;
			Control.Scroll -= OnScroll;
			Control.SizeChanged -= OnSizeChanged;
			Control.PaintOverlay -= OnPaintOverlay;
			Control.DoubleClick -= OnDoubleClick;
			Control.Scroll -= OnControlScroll;
			Control.MouseWheel -= OnControlMouseWheel;
			Control.ZoomFactorChanged -= OnControlZoomFactorChanged;
		}
		APEnvironment.OptionStorage.OptionChanged -= new OptionEventHandler(OnOptionChanged);
		Attrs.AttributsChanged -= OnAttributsChanged;
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureChanged -= new SignatureChangedEventHandler(OnLMMSignatureChanged);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureInserted -= new SignatureChangedEventHandler(OnLMMSignatureChanged);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).SignatureDeleted -= new SignatureChangedEventHandler(OnLMMSignatureChanged);
		if (APEnvironment.BPMgrOrNull != null)
		{
			((IBPManager)APEnvironment.BPMgrOrNull).BreakpointSet -= new BPEventHandler(OnBreakpointSet);
			((IBPManager)APEnvironment.BPMgrOrNull).BreakpointCleared -= new BPEventHandler(OnBreakpointSet);
		}
		((IObjectManager6)APEnvironment.ObjectMgr).ProjectLoadFinished -= new ProjectLoadFinishedEventHandler(OnObjectMgrProjectLoadFinished);
		if (_cfcDefaultFont != null)
		{
			_cfcDefaultFont.Dispose();
		}
		if (_toolTip != null)
		{
			_toolTip.Dispose();
			_toolTip = null;
		}
		if (_routingContextMenu != null)
		{
			_routingContextMenu.Dispose();
			_routingContextMenu = null;
		}
		if (EditParametersExecutor != null && EditParametersExecutor.Presenter != null)
		{
			((IDisposable)EditParametersExecutor.Presenter).Dispose();
		}
	}

	public Rectangle GetBoundingRectangle()
	{
		return _routingTable.GetBoundingRectangle();
	}

	internal void GetCurrentWorkingSheetSettings(out bool bAutoUpdate, out Size size, out Rectangle boundingRectangle)
	{
		bAutoUpdate = Control.AutoUpdateCanvasSize;
		size = PixelToGrid(Control.CanvasSize);
		boundingRectangle = GetBoundingRectangle();
	}

	internal void GetCurrentPageSize(out Size pageSize, out int marginWidth)
	{
		pageSize = Size.Empty;
		marginWidth = 0;
		using (IEnumerator<ICFCPage> enumerator = Common.GetPages(Host.ImplementationObject).GetEnumerator())
		{
			if (enumerator.MoveNext())
			{
				ICFCPage current = enumerator.Current;
				pageSize = ((ICFCItem)current).Bounds.Size;
				marginWidth = current.MarginWidth;
			}
		}
		if (pageSize.Width <= 0)
		{
			pageSize.Width = OptionsHelper.DefaultPageWidth;
		}
		if (pageSize.Height <= 0)
		{
			pageSize.Height = OptionsHelper.DefaultPageHeight;
		}
		if (marginWidth <= 0)
		{
			marginWidth = OptionsHelper.DefaultMarginWidth;
		}
	}

	internal int SelectExecutionOrder()
	{
		if (SelectedItems.Length != 1)
		{
			return -1;
		}
		ICFCItem val = Host.ImplementationObject.Find(SelectedItems[0]);
		Debug.Assert(val != null);
		int executionOrder = Host.ImplementationObject.GetExecutionOrder(val);
		if (executionOrder < 0)
		{
			return -1;
		}
		int num = Host.ImplementationObject.Items.IndexOf(val);
		ICFCItem val2 = val;
		for (int num2 = num - 1; num2 >= 0; num2--)
		{
			ICFCItem val3 = Host.ImplementationObject.Items[num2];
			if (val3 is ICFCPage)
			{
				break;
			}
			if (Host.ImplementationObject.GetExecutionOrder(val3) >= 0)
			{
				val2 = val3;
			}
		}
		ICFCItem val4 = val;
		for (int i = num + 1; i < Host.ImplementationObject.Items.Count; i++)
		{
			ICFCItem val5 = Host.ImplementationObject.Items[i];
			if (val5 is ICFCPage)
			{
				break;
			}
			if (Host.ImplementationObject.GetExecutionOrder(val5) >= 0)
			{
				val4 = val5;
			}
		}
		int executionOrder2 = Host.ImplementationObject.GetExecutionOrder(val2);
		int executionOrder3 = Host.ImplementationObject.GetExecutionOrder(val4);
		SetExecutionOrderDialog setExecutionOrderDialog = new SetExecutionOrderDialog();
		setExecutionOrderDialog.Initialize(executionOrder, executionOrder2, executionOrder3);
		if (setExecutionOrderDialog.ShowDialog(Control) == DialogResult.OK)
		{
			return setExecutionOrderDialog.NewOrder;
		}
		return -1;
	}

	private void HandleInputTextChanged(long boxId)
	{
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ff: Invalid comparison between Unknown and I4
		//IL_0199: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			BeginUpdate(structuralChanges: true);
			Host.BeginCompoundAction();
			ICFCItem obj = Host.ImplementationObject.Find(boxId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			Debug.Assert(val != null);
			string text = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count]).Text;
			_ = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count + 1]).Text;
			IScanner obj2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
			Debug.Assert(obj2 != null);
			IToken val2 = default(IToken);
			if (obj2.Match((TokenType)15, true, ref val2) >= 0)
			{
				return;
			}
			IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, text, bForceLoadLibraries: true);
			Debug.Assert(enumerable != null);
			if (!enumerable.Any())
			{
				return;
			}
			ISignature2 val3 = enumerable.First();
			ISignature2 val4 = val3;
			if ((int)((ISignature)val3).POUType == 60)
			{
				val4 = Common.FindSignature(((ISignature)val3).ParentObjectGuid, out var _, bForceLoadLibraries: true);
				Debug.Assert(val4 != null);
			}
			LDictionary<string, IVariable> lDictionary = new LDictionary<string, IVariable>(CaseInsensitiveEqualityComparer.Singleton);
			IVariable2[] array = Common.LMM4_GetAllVariables(val4, bForceLoadLibraries: true);
			Debug.Assert(array != null);
			IVariable2[] array2 = array;
			foreach (IVariable2 val5 in array2)
			{
				if (((IVariable)val5).GetFlag((VarFlag)2) || ((IVariable)val5).GetFlag((VarFlag)8))
				{
					lDictionary[((IVariable)val5).OrgName] = (IVariable)(object)val5;
				}
			}
			for (int num = val.Inputs.Count - 1; num >= (val.EnEno ? 1 : 0); num--)
			{
				string text2 = ((ICFCText)val.Texts[num]).Text;
				if (lDictionary.ContainsKey(text2))
				{
					IVariable val6 = lDictionary[text2];
					MaybeChangeInputTypeOfComplexElement(boxId, num, val6.GetFlag((VarFlag)8), bRecordForUndo: true, val6.HasFlag((VarFlag)1073741824));
				}
			}
		}
		finally
		{
			Host.EndCompoundAction();
			EndUpdate(structuralChanges: true);
		}
	}

	private void HandleBoxTypeChanged(long boxId, bool bResetPins = false)
	{
		//IL_005c: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a8: Invalid comparison between Unknown and I4
		//IL_01ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_03b1: Unknown result type (might be due to invalid IL or missing references)
		//IL_03b8: Invalid comparison between Unknown and I4
		//IL_03dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_03e2: Unknown result type (might be due to invalid IL or missing references)
		//IL_03e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_03e8: Invalid comparison between Unknown and I4
		//IL_0407: Unknown result type (might be due to invalid IL or missing references)
		//IL_040b: Invalid comparison between Unknown and I4
		//IL_03ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_03ee: Invalid comparison between Unknown and I4
		//IL_0410: Unknown result type (might be due to invalid IL or missing references)
		//IL_0414: Invalid comparison between Unknown and I4
		//IL_03f0: Unknown result type (might be due to invalid IL or missing references)
		//IL_03f4: Invalid comparison between Unknown and I4
		//IL_0419: Unknown result type (might be due to invalid IL or missing references)
		//IL_0420: Invalid comparison between Unknown and I4
		//IL_048a: Unknown result type (might be due to invalid IL or missing references)
		//IL_048f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0491: Unknown result type (might be due to invalid IL or missing references)
		//IL_0495: Invalid comparison between Unknown and I4
		//IL_03f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_03fd: Invalid comparison between Unknown and I4
		//IL_0497: Unknown result type (might be due to invalid IL or missing references)
		//IL_049b: Invalid comparison between Unknown and I4
		//IL_0569: Unknown result type (might be due to invalid IL or missing references)
		//IL_0570: Invalid comparison between Unknown and I4
		//IL_0901: Unknown result type (might be due to invalid IL or missing references)
		//IL_0908: Invalid comparison between Unknown and I4
		//IL_090c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0913: Invalid comparison between Unknown and I4
		//IL_09bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_09c3: Invalid comparison between Unknown and I4
		//IL_0a7a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e3a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e41: Invalid comparison between Unknown and I4
		//IL_0c9b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0f4d: Unknown result type (might be due to invalid IL or missing references)
		long? num = null;
		try
		{
			BeginUpdate(structuralChanges: true);
			Host.BeginCompoundAction();
			ICFCItem obj = Host.ImplementationObject.Find(boxId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			Debug.Assert(val != null);
			string text = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count]).Text;
			string text2 = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count + 1]).Text;
			ClearParameters(boxId, bRecordForUndo: true, bParameters: true, bPreparedParameters: true);
			if ((int)Common.GetOperator(text) == 121 && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0))
			{
				SetKindOfCall(boxId, (KindOfCall)10, bRecordForUndo: true);
				while (val.Inputs.Count > (val.EnEno ? 1 : 0))
				{
					RemoveInputFromComplexElement(boxId, val.Inputs.Count - 1, bRecordForUndo: true);
				}
				while (val.Outputs.Count > (val.EnEno ? 1 : 0))
				{
					RemoveOutputFromComplexElement(boxId, val.Outputs.Count - 1, bRecordForUndo: true);
				}
				for (int i = (val.EnEno ? 1 : 0); i < val.Inputs.Count; i++)
				{
					ChangeInputTextOfComplexElement(boxId, i, string.Empty, bModifiable: false, bRecordForUndo: true);
				}
				for (int j = (val.EnEno ? 1 : 0); j < val.Outputs.Count; j++)
				{
					ChangeOutputTextOfComplexElement(boxId, j, string.Empty, bModifiable: false, bRecordForUndo: true);
				}
				for (int k = 0; k < val.Inputs.Count; k++)
				{
					MaybeChangeInputTypeOfComplexElement(boxId, k, bInOut: false, bRecordForUndo: true, bExtensibleInput: false);
				}
				ChangeInstanceTextOfBox(boxId, string.Empty, bModifiable: false, bRecordForUndo: true);
				return;
			}
			if ((int)Common.GetOperator(text) != 0)
			{
				SetKindOfCall(boxId, (KindOfCall)1, bRecordForUndo: true);
				while (val.Inputs.Count > (long)val.MaxInputPinCount + (long)(val.EnEno ? 1 : 0))
				{
					RemoveInputFromComplexElement(boxId, val.Inputs.Count - 1, bRecordForUndo: true);
				}
				while (val.Inputs.Count < (long)val.MinInputPinCount + (long)(val.EnEno ? 1 : 0))
				{
					AddInputToComplexElement(boxId, val.Inputs.Count, bInOut: false, bRecordForUndo: true, bExtensibleInput: false);
				}
				while (val.Outputs.Count > (long)val.MaxOutputPinCount + (long)(val.EnEno ? 1 : 0))
				{
					RemoveOutputFromComplexElement(boxId, val.Outputs.Count - 1, bRecordForUndo: true);
				}
				while (val.Outputs.Count < (long)val.MinOutputPinCount + (long)(val.EnEno ? 1 : 0))
				{
					AddOutputToComplexElement(boxId, val.Outputs.Count, bRecordForUndo: true);
				}
				for (int l = (val.EnEno ? 1 : 0); l < val.Inputs.Count; l++)
				{
					ChangeInputTextOfComplexElement(boxId, l, string.Empty, bModifiable: false, bRecordForUndo: true);
				}
				for (int m = (val.EnEno ? 1 : 0); m < val.Outputs.Count; m++)
				{
					ChangeOutputTextOfComplexElement(boxId, m, string.Empty, bModifiable: false, bRecordForUndo: true);
				}
				for (int n = 0; n < val.Inputs.Count; n++)
				{
					MaybeChangeInputTypeOfComplexElement(boxId, n, bInOut: false, bRecordForUndo: true, bExtensibleInput: false);
				}
				ChangeInstanceTextOfBox(boxId, string.Empty, bModifiable: false, bRecordForUndo: true);
				return;
			}
			IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, text, bForceLoadLibraries: true);
			Debug.Assert(enumerable != null);
			bool flag = false;
			if (!enumerable.Any())
			{
				return;
			}
			ISignature2 val2 = enumerable.First();
			ISignature2 val3 = val2;
			if ((int)((ISignature)val2).POUType == 60)
			{
				val3 = Common.FindSignature(((ISignature)val2).ParentObjectGuid, out var _, bForceLoadLibraries: false);
				Debug.Assert(val3 != null);
			}
			bool flag2 = false;
			bool flag3 = false;
			Operator pOUType = ((ISignature)val2).POUType;
			if ((int)pOUType <= 88)
			{
				if ((int)pOUType != 60)
				{
					if ((int)pOUType != 87)
					{
						if ((int)pOUType != 88)
						{
							goto IL_080c;
						}
						SetKindOfCall(boxId, (KindOfCall)3, bRecordForUndo: true);
						flag2 = true;
					}
					else
					{
						SetKindOfCall(boxId, (KindOfCall)4, bRecordForUndo: true);
						flag2 = false;
					}
				}
				else
				{
					IPreCompileContext precom2;
					ISignature val4 = (ISignature)(object)Common.FindSignature(Host.ObjectGuid, out precom2, bForceLoadLibraries: false);
					if (!bResetPins && (((ISignature)val3).ObjectGuid == Host.ObjectGuid || (val4 != null && val4.ParentObjectGuid == ((ISignature)val3).ObjectGuid)))
					{
						SetKindOfCall(boxId, (KindOfCall)7, bRecordForUndo: true);
						flag2 = false;
						flag3 = true;
					}
					else
					{
						pOUType = ((ISignature)val3).POUType;
						if ((int)pOUType != 88)
						{
							if ((int)pOUType == 93)
							{
								SetKindOfCall(boxId, (KindOfCall)5, bRecordForUndo: true);
								flag2 = false;
							}
							else
							{
								SetKindOfCall(boxId, (KindOfCall)0, bRecordForUndo: true);
								flag2 = false;
							}
						}
						else
						{
							SetKindOfCall(boxId, (KindOfCall)6, bRecordForUndo: true);
							flag2 = true;
						}
					}
				}
			}
			else if ((int)pOUType != 93)
			{
				if ((int)pOUType != 118)
				{
					if ((int)pOUType != 187)
					{
						goto IL_080c;
					}
					Debug.Fail("Not implemented yet.");
					flag2 = false;
				}
				else
				{
					flag2 = true;
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0))
					{
						bool flag4 = false;
						bool flag5 = false;
						bool flag6 = false;
						bool flag7 = false;
						ISignature2 val5 = null;
						ISignature val6 = null;
						ISignature val7 = null;
						ISignature val8 = null;
						val6 = (ISignature)(object)Common.FindSignature(((ISignature)val2).ParentObjectGuid, out var precom3, bForceLoadLibraries: false);
						Debug.Assert(val6 != null);
						val7 = (ISignature)(object)Common.FindSignature(Host.ObjectGuid, out precom3, bForceLoadLibraries: false);
						if (val7 != null)
						{
							val8 = (ISignature)(object)Common.FindSignature(val7.ParentObjectGuid, out precom3, bForceLoadLibraries: false);
						}
						if ((int)val7.POUType == 88)
						{
							string text3 = text.ToUpperInvariant();
							if (text3.Contains(val7.Name + "."))
							{
								string stName = text3.Replace(val7.Name + ".", "");
								IEnumerable<ISignature2> enumerable2 = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, stName, bForceLoadLibraries: false);
								Debug.Assert(enumerable2 != null);
								if (enumerable2.Any() && ((ISignature)enumerable2.First()).ObjectGuid == ((ISignature)val2).ObjectGuid)
								{
									flag6 = true;
								}
							}
							ISignature baseSignature = (ISignature)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetBaseSignature((ISignature2)(object)((val7 is ISignature2) ? val7 : null));
							if (baseSignature != null)
							{
								IEnumerable<ISignature2> enumerable3 = Common.FindSignaturesByName(Host.ProjectHandle, baseSignature.ObjectGuid, text3, bForceLoadLibraries: true);
								if (enumerable3 != null && enumerable3.Any())
								{
									foreach (ISignature2 item in enumerable)
									{
										if (((ISignature)item).ParentObjectGuid == baseSignature.ObjectGuid)
										{
											flag4 = true;
											val5 = item;
											break;
										}
									}
								}
								if (text3.Contains(baseSignature.Name + "."))
								{
									string stName2 = text3.Replace(baseSignature.Name + ".", "");
									IEnumerable<ISignature2> enumerable4 = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, stName2, bForceLoadLibraries: false);
									Debug.Assert(enumerable4 != null);
									if (enumerable4.Any())
									{
										foreach (ISignature2 item2 in enumerable)
										{
											if (((ISignature)item2).ObjectGuid == ((ISignature)val2).ObjectGuid)
											{
												flag6 = true;
											}
										}
									}
								}
							}
						}
						flag5 = val6.ObjectGuid == Host.ObjectGuid;
						flag7 = val8 != null && val6 != null && val8.ObjectGuid == val6.ObjectGuid;
						if (flag6)
						{
							SetKindOfCall(boxId, (KindOfCall)8, bRecordForUndo: true);
						}
						else if (flag4 && flag5)
						{
							SetKindOfCall(boxId, (KindOfCall)9, bRecordForUndo: true);
						}
						else if (flag5)
						{
							flag = true;
							SetKindOfCall(boxId, (KindOfCall)9, bRecordForUndo: true);
						}
						else if (flag4)
						{
							flag = true;
							SetKindOfCall(boxId, (KindOfCall)9, bRecordForUndo: true);
							val3 = val5;
						}
						else if (flag7)
						{
							flag2 = false;
							SetKindOfCall(boxId, (KindOfCall)9, bRecordForUndo: true);
						}
						else
						{
							SetKindOfCall(boxId, (KindOfCall)8, bRecordForUndo: true);
						}
					}
					else
					{
						SetKindOfCall(boxId, (KindOfCall)8, bRecordForUndo: true);
						flag2 = true;
					}
				}
			}
			else
			{
				SetKindOfCall(boxId, (KindOfCall)2, bRecordForUndo: true);
				flag2 = false;
			}
			goto IL_0818;
			IL_0818:
			LList<IVariable> lList = null;
			if (flag3)
			{
				while (val.Inputs.Count > (val.EnEno ? 1 : 0))
				{
					RemoveInputFromComplexElement(boxId, val.Inputs.Count - 1, bRecordForUndo: true);
				}
				while (val.Outputs.Count > (val.EnEno ? 1 : 0))
				{
					RemoveOutputFromComplexElement(boxId, val.Outputs.Count - 1, bRecordForUndo: true);
				}
			}
			else
			{
				LDictionary<string, IVariable> lDictionary = new LDictionary<string, IVariable>(CaseInsensitiveEqualityComparer.Singleton);
				LDictionary<string, IVariable> lDictionary2 = new LDictionary<string, IVariable>(CaseInsensitiveEqualityComparer.Singleton);
				LDictionary<string, IVariable> lDictionary3 = new LDictionary<string, IVariable>(1, CaseInsensitiveEqualityComparer.Singleton);
				LDictionary<string, IVariable> lDictionary4 = new LDictionary<string, IVariable>(CaseInsensitiveEqualityComparer.Singleton);
				lList = new LList<IVariable>();
				LList<IVariable> lList2 = new LList<IVariable>();
				IVariable2[] array = Common.LMM4_GetAllVariables(val3, bForceLoadLibraries: true);
				Debug.Assert(array != null);
				IVariable2[] array2 = array;
				foreach (IVariable2 val9 in array2)
				{
					if (Common.IsHidden((IVariable)(object)val9))
					{
						continue;
					}
					if (((IVariable)val9).GetFlag((VarFlag)2))
					{
						if (((int)((ISignature)val3).POUType == 87 || (int)((ISignature)val3).POUType == 118) && ((IVariable)val9).HasFlag((VarFlag)1073741824))
						{
							SetExtensibleInputs(boxId, bContainsExtensibleInputs: true, bRecordForUndo: true);
							int result = 1;
							lDictionary3[((IVariable)val9).OrgName] = (IVariable)(object)val9;
							if ((!((IVariable)val9).HasAttribute(Common.ST_MINIMAL_NUMBER) || !int.TryParse(((IVariable)val9).GetAttributeValue(Common.ST_MINIMAL_NUMBER), out result)) && ((IVariable)val9).HasAttribute(Common.ST_DEFAULT_NUMBER))
							{
								int.TryParse(((IVariable)val9).GetAttributeValue(Common.ST_DEFAULT_NUMBER), out result);
							}
							for (int num3 = 0; num3 < result; num3++)
							{
								lDictionary[((IVariable)val9).OrgName] = (IVariable)(object)val9;
								lList.Add((IVariable)(object)val9);
							}
						}
						else if ((int)((ISignature)val3).POUType != 88 || !((IVariable)val9).GetFlag((VarFlag)64))
						{
							lDictionary[((IVariable)val9).OrgName] = (IVariable)(object)val9;
							lList.Add((IVariable)(object)val9);
						}
						else
						{
							lDictionary2[((IVariable)val9).OrgName] = (IVariable)(object)val9;
						}
					}
					else if (((IVariable)val9).GetFlag((VarFlag)8))
					{
						lDictionary[((IVariable)val9).OrgName] = (IVariable)(object)val9;
						lList.Add((IVariable)(object)val9);
					}
					else if (((IVariable)val9).GetFlag((VarFlag)4))
					{
						lDictionary4[((IVariable)val9).OrgName] = (IVariable)(object)val9;
						lList2.Add((IVariable)(object)val9);
					}
				}
				for (int num4 = val.Inputs.Count - 1; num4 >= (val.EnEno ? 1 : 0); num4--)
				{
					string text4 = ((ICFCText)val.Texts[num4]).Text;
					if (lDictionary3.ContainsKey(text4))
					{
						IVariable val10 = lDictionary3[text4];
						MaybeChangeInputTypeOfComplexElement(boxId, num4, val10.GetFlag((VarFlag)8), bRecordForUndo: true, bExtensibleInput: true);
						lDictionary.Remove(text4);
					}
					else if (lDictionary.ContainsKey(text4))
					{
						IVariable val11 = lDictionary[text4];
						MaybeChangeInputTypeOfComplexElement(boxId, num4, val11.GetFlag((VarFlag)8), bRecordForUndo: true, bExtensibleInput: false);
						lDictionary.Remove(text4);
					}
					else
					{
						RemoveInputFromComplexElement(boxId, num4, bRecordForUndo: true);
					}
				}
				LList<string> lList3 = new LList<string>();
				foreach (KeyValuePair<string, IVariable> kvp2 in lDictionary)
				{
					if (RefactoringUpdatePinsContext != null && RefactoringUpdatePinsContext.OldSignature != null && RefactoringUpdatePinsContext.OldSignature.AllInputs.Any((IVariable p) => p.OrgName.Equals(kvp2.Key, StringComparison.InvariantCultureIgnoreCase)))
					{
						lList3.Add(kvp2.Key);
					}
				}
				int num5 = 0;
				foreach (IVariable variable2 in lList)
				{
					if (!lList3.Any((string p) => p.Equals(variable2.OrgName, StringComparison.InvariantCultureIgnoreCase)))
					{
						if (lDictionary.ContainsKey(variable2.OrgName))
						{
							AddInputToComplexElement(boxId, num5 + (val.EnEno ? 1 : 0), variable2.GetFlag((VarFlag)8), bRecordForUndo: true, lDictionary3.ContainsKey(variable2.OrgName));
							ChangeInputTextOfComplexElement(boxId, num5 + (val.EnEno ? 1 : 0), variable2.OrgName, bModifiable: true, bRecordForUndo: true);
						}
						num5++;
					}
				}
				num5 = 0;
				for (int num6 = val.Outputs.Count - 1; num6 >= (val.EnEno ? 1 : 0); num6--)
				{
					string text5 = ((ICFCText)val.Texts[val.Inputs.Count + num6]).Text;
					if (lDictionary4.ContainsKey(text5))
					{
						lDictionary4.Remove(text5);
					}
					else
					{
						RemoveOutputFromComplexElement(boxId, num6, bRecordForUndo: true);
					}
				}
				LList<string> lList4 = new LList<string>();
				foreach (KeyValuePair<string, IVariable> kvp in lDictionary4)
				{
					if (RefactoringUpdatePinsContext != null && RefactoringUpdatePinsContext.OldSignature != null && RefactoringUpdatePinsContext.OldSignature.Outputs.Any((IVariable p) => p.OrgName.Equals(kvp.Key, StringComparison.InvariantCultureIgnoreCase)))
					{
						lList4.Add(kvp.Key);
					}
				}
				foreach (IVariable variable in lList2)
				{
					if (!lList4.Any((string p) => p.Equals(variable.OrgName, StringComparison.InvariantCultureIgnoreCase)))
					{
						if (lDictionary4.ContainsKey(variable.OrgName))
						{
							AddOutputToComplexElement(boxId, num5 + (val.EnEno ? 1 : 0), bRecordForUndo: true);
							ChangeOutputTextOfComplexElement(boxId, num5 + (val.EnEno ? 1 : 0), variable.OrgName, bModifiable: true, bRecordForUndo: true);
						}
						num5++;
					}
				}
			}
			IVariable[] array3 = lList?.ToArray() ?? ((ISignature)val3).AllInputs;
			for (int num7 = array3.Length - 1; num7 >= 0; num7--)
			{
				if ((int)((ISignature)val3).POUType == 88 && array3[num7].HasAttribute("input_constant"))
				{
					ICFCParameter2 parameterFromSignature = Common.GetParameterFromSignature(null, array3[num7]);
					Debug.Assert(parameterFromSignature != null);
					if (parameterFromSignature != null)
					{
						AddParameter(boxId, (ICFCParameter)(object)parameterFromSignature, bPreparedParameter: false, bRecordForUndo: true);
						RemoveInputFromComplexElement(boxId, num7, bRecordForUndo: true);
					}
				}
			}
			if (flag2 && Host is CFCEditor && !((CFCEditor)Host).IsExcludedFromBuild)
			{
				if (text2 == null || text2.Trim().Length == 0)
				{
					string text6 = "???";
					IAutoNameServiceProvider val12 = APEnvironment.CreateAutoNameServiceProvider();
					Debug.Assert(val12 != null);
					if (SmartCodingOptionsHelper.EnableFBAutoName)
					{
						text6 = val12.AutoNameSerice.GetNameProposal(Host.ProjectHandle, Host.ObjectGuid, text);
					}
					ChangeInstanceTextOfBox(boxId, flag ? " " : text6, bModifiable: true, bRecordForUndo: true);
					GfxCell cellForItem = GetCellForItem(((ICFCItem)(ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count + 1]).Id);
					if (cellForItem != null && cellForItem is CFCSynEdTextCell)
					{
						((CFCSynEdTextCell)cellForItem).AutoTextPrepared = true;
						num = ((CFCSynEdTextCell)cellForItem).ItemId;
					}
					if (Host is CFCEditor)
					{
						((CFCEditor)Host).LastAutoName = text6;
					}
				}
			}
			else
			{
				text2 = string.Empty;
				ChangeInstanceTextOfBox(boxId, text2, bModifiable: false, bRecordForUndo: true);
			}
			return;
			IL_080c:
			SetKindOfCall(boxId, (KindOfCall)0, bRecordForUndo: true);
			flag2 = false;
			goto IL_0818;
		}
		finally
		{
			Host.EndCompoundAction();
			EndUpdate(structuralChanges: true);
			if (num.HasValue && GetCellForItem(num.Value) is CFCSynEdTextCell cFCSynEdTextCell)
			{
				cFCSynEdTextCell.AutoTextPrepared = true;
				cFCSynEdTextCell.BeginEdit();
			}
		}
	}

	public void CheckOverlappingPins()
	{
		CFCPinCell cFCPinCell = null;
		OverlappingPinVisitor overlappingPinVisitor = new OverlappingPinVisitor(this);
		Host.GetReducedImplementationObject(includePage: false).Accept((ICFCItemVisitor)(object)overlappingPinVisitor);
		ICFCPin[] overlappingPins = overlappingPinVisitor.OverlappingPins;
		ICFCPin[] array;
		if (overlappingPins != null && overlappingPins.Length != 0)
		{
			array = overlappingPins;
			foreach (ICFCPin val in array)
			{
				if (GetCellForItem(((ICFCItem)val).Id) is CFCPinCell cFCPinCell2)
				{
					cFCPinCell2.PretendsToBeConnected = true;
				}
			}
		}
		ResetOverlappingPinVisitor resetOverlappingPinVisitor = new ResetOverlappingPinVisitor(this);
		Host.GetReducedImplementationObject(includePage: false).Accept((ICFCItemVisitor)(object)resetOverlappingPinVisitor);
		ICFCPin[] resetPins = resetOverlappingPinVisitor.ResetPins;
		cFCPinCell = null;
		array = resetPins;
		foreach (ICFCPin val2 in array)
		{
			if (GetCellForItem(((ICFCItem)val2).Id) is CFCPinCell cFCPinCell3)
			{
				cFCPinCell3.PretendsToBeConnected = false;
			}
		}
	}

	private void HandleComposerTypeChanged(long composerId)
	{
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_0118: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			BeginUpdate(structuralChanges: true);
			Host.BeginCompoundAction();
			ICFCItem obj = Host.ImplementationObject.Find(composerId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			Debug.Assert(val != null);
			string text = ((ICFCText)val.Texts[val.Inputs.Count]).Text;
			IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, text, bForceLoadLibraries: true);
			if (enumerable == null || !enumerable.Any())
			{
				return;
			}
			IVariable[] array = Array.ConvertAll(Common.LMM4_GetAllVariables(enumerable.First(), bForceLoadLibraries: true), (IVariable2 variable) => (IVariable)(object)variable);
			LDictionary<string, string> lDictionary = new LDictionary<string, string>(CaseInsensitiveEqualityComparer.Singleton);
			IVariable[] array2 = array;
			foreach (IVariable val2 in array2)
			{
				if (!Common.IsHidden(val2))
				{
					lDictionary[val2.OrgName] = val2.OrgName;
				}
			}
			for (int num = val.Inputs.Count - 1; num >= 0; num--)
			{
				string text2 = ((ICFCText)val.Texts[num]).Text;
				if (lDictionary.ContainsKey(text2))
				{
					lDictionary.Remove(text2);
				}
				else
				{
					RemoveInputFromComplexElement(composerId, num, bRecordForUndo: true);
				}
			}
			int num2 = 0;
			LList<string> lList = new LList<string>();
			foreach (KeyValuePair<string, string> kvp in lDictionary)
			{
				if (RefactoringUpdatePinsContext != null && RefactoringUpdatePinsContext.OldSignature != null && RefactoringUpdatePinsContext.OldSignature.All.Any((IVariable p) => p.OrgName.Equals(kvp.Key, StringComparison.InvariantCultureIgnoreCase)))
				{
					lList.Add(kvp.Key);
				}
			}
			array2 = array;
			foreach (IVariable variable2 in array2)
			{
				if (!Common.IsHidden(variable2) && !lList.Any((string p) => p.Equals(variable2.OrgName, StringComparison.InvariantCultureIgnoreCase)))
				{
					if (lDictionary.ContainsKey(variable2.OrgName))
					{
						AddInputToComplexElement(composerId, num2, variable2.GetFlag((VarFlag)8), bRecordForUndo: true, bExtensibleInput: false);
						ChangeInputTextOfComplexElement(composerId, num2, variable2.OrgName, bModifiable: true, bRecordForUndo: true);
					}
					num2++;
				}
			}
		}
		finally
		{
			Host.EndCompoundAction();
			EndUpdate(structuralChanges: true);
		}
	}

	private void HandleSelectorTypeChanged(long selectorId)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0110: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			BeginUpdate(structuralChanges: true);
			Host.BeginCompoundAction();
			ICFCItem obj = Host.ImplementationObject.Find(selectorId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			Debug.Assert(val != null);
			string text = ((ICFCText)val.Texts[0]).Text;
			IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(Host.ProjectHandle, Host.ObjectGuid, text, bForceLoadLibraries: true);
			if (enumerable == null || !enumerable.Any())
			{
				return;
			}
			IVariable[] array = Array.ConvertAll(Common.LMM4_GetAllVariables(enumerable.First(), bForceLoadLibraries: true), (IVariable2 variable) => (IVariable)(object)variable);
			LDictionary<string, string> lDictionary = new LDictionary<string, string>(CaseInsensitiveEqualityComparer.Singleton);
			IVariable[] array2 = array;
			foreach (IVariable val2 in array2)
			{
				if (!Common.IsHidden(val2))
				{
					lDictionary[val2.OrgName] = val2.OrgName;
				}
			}
			for (int num = val.Outputs.Count - 1; num >= 0; num--)
			{
				string text2 = ((ICFCText)val.Texts[num + 1]).Text;
				if (lDictionary.ContainsKey(text2))
				{
					lDictionary.Remove(text2);
				}
				else
				{
					RemoveOutputFromComplexElement(selectorId, num, bRecordForUndo: true);
				}
			}
			int num2 = 0;
			LList<string> lList = new LList<string>();
			foreach (KeyValuePair<string, string> kvp in lDictionary)
			{
				if (RefactoringUpdatePinsContext != null && RefactoringUpdatePinsContext.OldSignature != null && RefactoringUpdatePinsContext.OldSignature.All.Any((IVariable p) => p.OrgName.Equals(kvp.Key, StringComparison.InvariantCultureIgnoreCase)))
				{
					lList.Add(kvp.Key);
				}
			}
			array2 = array;
			foreach (IVariable variable2 in array2)
			{
				if (!Common.IsHidden(variable2) && !lList.Any((string p) => p.Equals(variable2.OrgName, StringComparison.InvariantCultureIgnoreCase)))
				{
					if (lDictionary.ContainsKey(variable2.OrgName))
					{
						AddOutputToComplexElement(selectorId, num2, bRecordForUndo: true);
						ChangeOutputTextOfComplexElement(selectorId, num2, variable2.OrgName, bModifiable: true, bRecordForUndo: true);
					}
					num2++;
				}
			}
		}
		finally
		{
			Host.EndCompoundAction();
			EndUpdate(structuralChanges: true);
		}
	}

	private void HandleSourceConnectionMarkChanged(long sourceConnectionMarkId, string oldName)
	{
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		ICFCItem obj = Host.ImplementationObject.Find(sourceConnectionMarkId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid);
		Debug.Assert(val.Texts != null);
		Debug.Assert(val.Texts.Count == 1);
		string text = ((ICFCText)val.Texts[0]).Text;
		if (Common.GetSourceConnectionMark(Host.ImplementationObject, text, sourceConnectionMarkId, out var _) != null)
		{
			string text2 = text;
			text = Common.GetUniqueConnectionMarkName(Host.ImplementationObject, text2, alwaysAppendNumber: false);
			Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, val.Texts[0].Id, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
			APEnvironment.MessageService.Warning(string.Format(Strings.ChangedSourceConnectionName, text, text2), "CFCEditorWarningSourceConnectionNameChanged", (object[])null);
		}
		foreach (ICFCItem sinkConnectionMark in Common.GetSinkConnectionMarks(Host.ImplementationObject, oldName))
		{
			ICFCElement val2 = (ICFCElement)(object)((sinkConnectionMark is ICFCElement) ? sinkConnectionMark : null);
			Debug.Assert(val2 != null);
			Debug.Assert(TypeGuidAttribute.FromObject((object)val2).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid);
			Debug.Assert(val2.Texts != null);
			Debug.Assert(val2.Texts.Count == 1);
			Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, val2.Texts[0].Id, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
		}
	}

	private void HandleSinkConnectionMarkChanged(long sinkConnectionMarkId, string oldName)
	{
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		ICFCItem obj = Host.ImplementationObject.Find(sinkConnectionMarkId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid);
		Debug.Assert(val.Texts != null);
		Debug.Assert(val.Texts.Count == 1);
		string text = ((ICFCText)val.Texts[0]).Text;
		ICFCElement sourceConnectionMark = Common.GetSourceConnectionMark(Host.ImplementationObject, text, null, out var ambiguous);
		if (sourceConnectionMark != null)
		{
			return;
		}
		sourceConnectionMark = Common.GetSourceConnectionMark(Host.ImplementationObject, oldName, null, out ambiguous);
		if (sourceConnectionMark == null)
		{
			return;
		}
		Debug.Assert(TypeGuidAttribute.FromObject((object)sourceConnectionMark).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid);
		Debug.Assert(sourceConnectionMark.Texts != null);
		Debug.Assert(sourceConnectionMark.Texts.Count == 1);
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, sourceConnectionMark.Texts[0].Id, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
		foreach (ICFCItem sinkConnectionMark in Common.GetSinkConnectionMarks(Host.ImplementationObject, oldName))
		{
			val = (ICFCElement)(object)((sinkConnectionMark is ICFCElement) ? sinkConnectionMark : null);
			Debug.Assert(val != null);
			Debug.Assert(TypeGuidAttribute.FromObject((object)val).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid);
			Debug.Assert(val.Texts != null);
			Debug.Assert(val.Texts.Count == 1);
			Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, val.Texts[0].Id, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: false);
		}
	}

	private long? InsertNewCustomObject(ICFCCustomToolBoxItem customToolBoxItem, Point pointControl, out ICFCText primaryText)
	{
		//IL_01ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_022c: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_025f: Unknown result type (might be due to invalid IL or missing references)
		primaryText = null;
		try
		{
			if (!Host.AttemptToModify())
			{
				return null;
			}
			if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length != 1)
			{
				return null;
			}
			Point point = Control.PointToCanvas(pointControl);
			ICFCElement val = null;
			bool flag = true;
			val = APEnvironment.CreateCFCBoxElement();
			ICFCItem val2 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
			ICFCItem val3 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
			ICFCItem val4 = (ICFCItem)(object)APEnvironment.CreateCFCOutputPin();
			ICFCText val5 = APEnvironment.CreateCFCText();
			val5.Modifiable = false;
			val5.Text = string.Empty;
			ICFCText val6 = APEnvironment.CreateCFCText();
			val6.Modifiable = false;
			val6.Text = string.Empty;
			ICFCText val7 = APEnvironment.CreateCFCText();
			val7.Modifiable = false;
			val7.Text = string.Empty;
			ICFCText val8 = APEnvironment.CreateCFCText();
			val8.Modifiable = true;
			val8.Text = (string.IsNullOrEmpty(customToolBoxItem.DefaultBoxType) ? "???" : customToolBoxItem.DefaultBoxType);
			primaryText = val8;
			ICFCText val9 = APEnvironment.CreateCFCText();
			ICFCCustomToolBoxItem2 val10 = (ICFCCustomToolBoxItem2)(object)((customToolBoxItem is ICFCCustomToolBoxItem2) ? customToolBoxItem : null);
			val9.Modifiable = val10 != null && !string.IsNullOrEmpty(val10.DefaultBoxInstance);
			val9.Text = ((val10 != null && !string.IsNullOrEmpty(val10.DefaultBoxInstance)) ? val10.DefaultBoxInstance : string.Empty);
			val.Inputs.Add(val2);
			val.Inputs.Add(val3);
			val.Outputs.Add(val4);
			val.Texts.Add((ICFCItem)(object)val5);
			val.Texts.Add((ICFCItem)(object)val6);
			val.Texts.Add((ICFCItem)(object)val7);
			val.Texts.Add((ICFCItem)(object)val8);
			val.Texts.Add((ICFCItem)(object)val9);
			if (val != null)
			{
				Rectangle rect = new Rectangle(point, Size.Empty);
				Rectangle bounds = PixelToGrid(rect);
				((ICFCItem)val).Bounds = bounds;
				if (val is ICFCElement2)
				{
					if (Control.DanglingCellsArea == null)
					{
						((ICFCElement2)val).PageArea = (PageArea)0;
					}
					else if (Control.DanglingCellsArea.Rectangle.Contains(point))
					{
						((ICFCElement2)val).PageArea = (PageArea)0;
					}
					else if (point.X <= Control.DanglingCellsArea.Rectangle.Left)
					{
						((ICFCElement2)val).PageArea = (PageArea)1;
						((ICFCItem)val).Bounds = new Rectangle(1, ((ICFCItem)val).Bounds.Y, ((ICFCItem)val).Bounds.Width, ((ICFCItem)val).Bounds.Height);
					}
					else
					{
						((ICFCElement2)val).PageArea = (PageArea)2;
						((ICFCItem)val).Bounds = new Rectangle((_pageSize.Width - _pageMarginWidth) / GridSize + 1, ((ICFCItem)val).Bounds.Y, ((ICFCItem)val).Bounds.Width, ((ICFCItem)val).Bounds.Height);
					}
				}
				Host.PerformAction((IUndoableAction)(object)new TopologicalInsertAction(Host, (ICFCItem)(object)val, alwaysAssignNewIds: false), recordForUndo: true, restoreOldSelection: false);
				if (flag)
				{
					HandleBoxTypeChanged(((ICFCItem)val).Id);
				}
			}
			if (val != null)
			{
				if (SmartCodingOptionsHelper.EnableAutoDeclare && !string.IsNullOrEmpty(val9.Text))
				{
					IAutoDeclareService4 obj = APEnvironment.CreateAutoDeclareService();
					Debug.Assert(obj != null);
					IAutoDeclare[] array = obj.Invoke2(Host.ProjectHandle, Host.ObjectGuid, val9.Text, false, customToolBoxItem.DefaultBoxType, (string)null);
					if (array != null && array.Length == 1 && array[0] != null && !array[0].Name.Equals(val9.Text, StringComparison.InvariantCultureIgnoreCase))
					{
						ChangeInstanceTextOfBox(((ICFCItem)val).Id, array[0].Name, bModifiable: true, bRecordForUndo: true);
					}
				}
				return ((ICFCItem)val).Id;
			}
			return null;
		}
		catch (Exception ex)
		{
			APEnvironment.MessageService.Error(ex.Message, "CFCEditorExceptionDruingInsertOfNewCustomToolboxItem", new object[1] { ex });
			return null;
		}
	}

	private long? InsertNewObject(ItemType toolBoxItem, Point pointControl, out ICFCText primaryText, string stText = "???")
	{
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Expected I4, but got Unknown
		//IL_02bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_02d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_02da: Expected O, but got Unknown
		//IL_036d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0386: Unknown result type (might be due to invalid IL or missing references)
		//IL_038c: Expected O, but got Unknown
		//IL_058a: Unknown result type (might be due to invalid IL or missing references)
		//IL_05f8: Unknown result type (might be due to invalid IL or missing references)
		//IL_05ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_05a9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0765: Unknown result type (might be due to invalid IL or missing references)
		//IL_0757: Unknown result type (might be due to invalid IL or missing references)
		//IL_0702: Unknown result type (might be due to invalid IL or missing references)
		//IL_06f4: Unknown result type (might be due to invalid IL or missing references)
		//IL_06b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_061a: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(stText))
		{
			stText = "???";
		}
		primaryText = null;
		_nAddPinToComplexElementId = null;
		try
		{
			if (!Host.AttemptToModify())
			{
				return null;
			}
			if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length != 1)
			{
				return null;
			}
			Point point = Control.PointToCanvas(pointControl);
			ICFCElement val = null;
			bool flag = false;
			switch (toolBoxItem - 3)
			{
			case 0:
				val = APEnvironment.CreateCFCInputElement();
				SetTextForSimpleElements(val, stText, out primaryText);
				break;
			case 1:
				val = APEnvironment.CreateCFCOutputElement();
				SetTextForSimpleElements(val, stText, out primaryText);
				break;
			case 2:
			{
				val = APEnvironment.CreateCFCBoxElement();
				ICFCItem val3 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
				ICFCItem val4 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
				ICFCItem val5 = (ICFCItem)(object)APEnvironment.CreateCFCOutputPin();
				ICFCText val6 = APEnvironment.CreateCFCText();
				val6.Modifiable = false;
				val6.Text = string.Empty;
				ICFCText val7 = APEnvironment.CreateCFCText();
				val7.Modifiable = false;
				val7.Text = string.Empty;
				ICFCText val8 = APEnvironment.CreateCFCText();
				val8.Modifiable = false;
				val8.Text = string.Empty;
				ICFCText val9 = APEnvironment.CreateCFCText();
				val9.Modifiable = true;
				val9.Text = stText;
				primaryText = val9;
				ICFCText val10 = APEnvironment.CreateCFCText();
				val10.Modifiable = false;
				val10.Text = string.Empty;
				val.Inputs.Add(val3);
				val.Inputs.Add(val4);
				val.Outputs.Add(val5);
				val.Texts.Add((ICFCItem)(object)val6);
				val.Texts.Add((ICFCItem)(object)val7);
				val.Texts.Add((ICFCItem)(object)val8);
				val.Texts.Add((ICFCItem)(object)val9);
				val.Texts.Add((ICFCItem)(object)val10);
				break;
			}
			case 3:
				val = APEnvironment.CreateCFCJumpElement();
				SetTextForSimpleElements(val, stText, out primaryText);
				break;
			case 4:
				val = APEnvironment.CreateCFCLabelElement();
				SetTextForSimpleElements(val, stText, out primaryText);
				break;
			case 5:
				val = APEnvironment.CreateCFCReturnElement();
				break;
			case 6:
			{
				val = APEnvironment.CreateCFCComposerElement();
				ICFCItem val16 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
				ICFCItem val17 = (ICFCItem)(object)APEnvironment.CreateCFCInputPin();
				ICFCText val18 = APEnvironment.CreateCFCText();
				val18.Modifiable = true;
				val18.Text = string.Empty;
				ICFCText val19 = APEnvironment.CreateCFCText();
				val19.Modifiable = true;
				val19.Text = string.Empty;
				val.Inputs.Add(val16);
				val.Inputs.Add(val17);
				val.Texts.Insert(0, (ICFCItem)(object)val18);
				val.Texts.Insert(1, (ICFCItem)(object)val19);
				((ICFCText)val.Texts[2]).Text = stText;
				primaryText = (ICFCText)val.Texts[2];
				break;
			}
			case 7:
			{
				val = APEnvironment.CreateCFCSelectorElement();
				ICFCItem val11 = (ICFCItem)(object)APEnvironment.CreateCFCOutputPin();
				ICFCItem val12 = (ICFCItem)(object)APEnvironment.CreateCFCOutputPin();
				ICFCText val13 = APEnvironment.CreateCFCText();
				val13.Modifiable = true;
				val13.Text = string.Empty;
				ICFCText val14 = APEnvironment.CreateCFCText();
				val14.Modifiable = true;
				val14.Text = string.Empty;
				val.Outputs.Add(val11);
				val.Outputs.Add(val12);
				val.Texts.Add((ICFCItem)(object)val13);
				val.Texts.Add((ICFCItem)(object)val14);
				((ICFCText)val.Texts[0]).Text = stText;
				primaryText = (ICFCText)val.Texts[0];
				break;
			}
			case 8:
				val = APEnvironment.CreateCFCCommentElement();
				SetTextForSimpleElements(val, Strings.EnterYourCommentHere, out primaryText);
				break;
			case 9:
			{
				GfxCell gfxCell2 = Control.GetCellAt(Control.PointToCanvas(pointControl));
				while (gfxCell2 != null && gfxCell2.Parent != null)
				{
					gfxCell2 = gfxCell2.Parent;
				}
				ICFCElement val15 = null;
				if (gfxCell2 != null && gfxCell2 is CFCCell)
				{
					ICFCItem obj2 = Host.ImplementationObject.Find(((CFCCell)gfxCell2).ItemId);
					val15 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
				}
				if (val15 != null && val15.Inputs.Count + 1 <= val15.MaxInputPinCount)
				{
					_nAddPinToComplexElementId = ((ICFCItem)val15).Id;
					Host.PerformActions(AddInputPinToComplexElementExecutor, bRecordForUndo: true, restoreOldSelection: false);
				}
				break;
			}
			case 10:
			{
				GfxCell gfxCell = Control.GetCellAt(Control.PointToCanvas(pointControl));
				while (gfxCell != null && gfxCell.Parent != null)
				{
					gfxCell = gfxCell.Parent;
				}
				ICFCElement val2 = null;
				if (gfxCell != null && gfxCell is CFCCell)
				{
					ICFCItem obj = Host.ImplementationObject.Find(((CFCCell)gfxCell).ItemId);
					val2 = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				}
				if (val2 != null && val2.Outputs.Count + 1 <= val2.MaxOutputPinCount)
				{
					_nAddPinToComplexElementId = ((ICFCItem)val2).Id;
					Host.PerformActions(AddOutputPinToComplexElementExecutor, bRecordForUndo: true, restoreOldSelection: false);
				}
				break;
			}
			case 11:
				val = APEnvironment.CreateCFCSourceConnectionMark();
				SetTextForSimpleElements(val, Common.GetUniqueConnectionMarkName(Host.ImplementationObject, "C", alwaysAppendNumber: true), out primaryText);
				break;
			case 12:
				val = APEnvironment.CreateCFCSinkConnectionMark();
				SetTextForSimpleElements(val, stText, out primaryText);
				break;
			}
			if (val != null)
			{
				Rectangle rect = new Rectangle(point, Size.Empty);
				Rectangle bounds = PixelToGrid(rect);
				((ICFCItem)val).Bounds = bounds;
				if (val is ICFCElement2)
				{
					Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
					if (Control.DanglingCellsArea == null)
					{
						if (guid == APEnvironment.CFCInputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)3;
						}
						else if (guid == APEnvironment.CFCOutputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)4;
						}
						else
						{
							((ICFCElement2)val).PageArea = (PageArea)0;
						}
					}
					else if (Control.DanglingCellsArea.Rectangle.Contains(point))
					{
						if (guid == APEnvironment.CFCInputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)3;
						}
						else if (guid == APEnvironment.CFCOutputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)4;
							point.Offset(4 * GridSize, 0);
							if (point.X > Control.DanglingCellsArea.Rectangle.Right)
							{
								((ICFCItem)val).Bounds = new Rectangle((_pageSize.Width - _pageMarginWidth) / GridSize + 1, ((ICFCItem)val).Bounds.Y, ((ICFCItem)val).Bounds.Width, ((ICFCItem)val).Bounds.Height);
							}
						}
						else
						{
							((ICFCElement2)val).PageArea = (PageArea)0;
						}
					}
					else if (point.X <= Control.DanglingCellsArea.Rectangle.Left)
					{
						if (guid == APEnvironment.CFCInputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)3;
						}
						else
						{
							((ICFCElement2)val).PageArea = (PageArea)1;
						}
						((ICFCItem)val).Bounds = new Rectangle(1, ((ICFCItem)val).Bounds.Y, ((ICFCItem)val).Bounds.Width, ((ICFCItem)val).Bounds.Height);
					}
					else
					{
						if (guid == APEnvironment.CFCOutputElementTypeGuid)
						{
							((ICFCElement2)val).PageArea = (PageArea)4;
						}
						else
						{
							((ICFCElement2)val).PageArea = (PageArea)2;
						}
						((ICFCItem)val).Bounds = new Rectangle((_pageSize.Width - _pageMarginWidth) / GridSize + 1, ((ICFCItem)val).Bounds.Y, ((ICFCItem)val).Bounds.Width, ((ICFCItem)val).Bounds.Height);
					}
				}
				Host.PerformAction((IUndoableAction)(object)new TopologicalInsertAction(Host, (ICFCItem)(object)val, alwaysAssignNewIds: false), recordForUndo: true, restoreOldSelection: false);
				if (flag)
				{
					HandleBoxTypeChanged(((ICFCItem)val).Id);
				}
			}
			if (val != null)
			{
				return ((ICFCItem)val).Id;
			}
			return null;
		}
		catch (Exception ex)
		{
			APEnvironment.MessageService.Error(ex.Message, "CFCEditorExceptionDuringInsertionOfANewToolboxItem", new object[1] { ex });
			return null;
		}
	}

	private static void SetTextForSimpleElements(ICFCElement element, string stText, out ICFCText modifiedText)
	{
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Expected O, but got Unknown
		Debug.Assert(element != null);
		Debug.Assert(element.Texts != null);
		Debug.Assert(element.Texts.Count == 1);
		modifiedText = (ICFCText)element.Texts[0];
		modifiedText.Text = stText;
	}

	private void AddInputToComplexElement(long elementId, int nInput, bool bInOut, bool bRecordForUndo, bool bExtensibleInput)
	{
		Host.PerformAction((IUndoableAction)(object)new AddPinToComplexElementAction(Host, elementId, nInput, (PinDirection)(bInOut ? 2 : 0), bExtensibleInput), bRecordForUndo, restoreOldSelection: false);
	}

	private void RemoveInputFromComplexElement(long elementId, int nInput, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new RemovePinFromComplexElementAction(Host, elementId, nInput, bInput: true), bRecordForUndo, restoreOldSelection: false);
	}

	private void RemoveOutputFromComplexElement(long elementId, int nOutput, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new RemovePinFromComplexElementAction(Host, elementId, nOutput, bInput: false), bRecordForUndo, restoreOldSelection: false);
	}

	private void AddOutputToComplexElement(long elementId, int nOutput, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new AddPinToComplexElementAction(Host, elementId, nOutput, (PinDirection)1), bRecordForUndo, restoreOldSelection: false);
	}

	private void ChangeInputTextOfComplexElement(long elementId, int nIndex, string st, bool bModifiable, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, elementId, nIndex, bInput: true, st, bModifiable), bRecordForUndo, restoreOldSelection: false);
	}

	private void ChangeOutputTextOfComplexElement(long elementId, int nIndex, string st, bool bModifiable, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, elementId, nIndex, bInput: false, st, bModifiable), bRecordForUndo, restoreOldSelection: false);
	}

	private void MaybeChangeInputTypeOfComplexElement(long elementId, int nIndex, bool bInOut, bool bRecordForUndo, bool bExtensibleInput)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Invalid comparison between Unknown and I4
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0050: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Expected O, but got Unknown
		//IL_00ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d2: Unknown result type (might be due to invalid IL or missing references)
		//IL_012d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0137: Expected O, but got Unknown
		ICFCItem obj = Host.ImplementationObject.Find(elementId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		if ((bInOut && (int)((ICFCPin)val.Inputs[nIndex]).Direction == 2) || (!bInOut && (int)((ICFCPin)val.Inputs[nIndex]).Direction == 0 && !bExtensibleInput))
		{
			return;
		}
		try
		{
			Host.BeginCompoundAction();
			IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(Host.ImplementationObject, (ICFCPin)val.Inputs[nIndex]);
			ICFCConnection val2 = ((associatedConnections != null && associatedConnections.Count > 0) ? associatedConnections[0] : null);
			ICFCPin val3 = ((val2 != null) ? val2.SourcePin : null);
			string text = ((ICFCText)val.Texts[nIndex]).Text;
			bool modifiable = ((ICFCText)val.Texts[nIndex]).Modifiable;
			RemoveInputFromComplexElement(elementId, nIndex, bRecordForUndo);
			AddInputToComplexElement(elementId, nIndex, bInOut, bRecordForUndo, bExtensibleInput);
			ChangeInputTextOfComplexElement(elementId, nIndex, text, modifiable, bRecordForUndo);
			if (val3 != null)
			{
				ICFCConnection val4 = APEnvironment.CreateCFCConnection();
				Debug.Assert(val4 != null);
				val4.SourcePin = val3;
				val4.DestinationPin = (ICFCPin)val.Inputs[nIndex];
				Host.PerformAction((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val4, -1, bAlwaysAssignNewIds: false, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null), bRecordForUndo, restoreOldSelection: false);
			}
		}
		finally
		{
			Host.EndCompoundAction();
		}
	}

	private void ChangeInstanceTextOfBox(long boxId, string st, bool bModifiable, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, boxId, bInstance: true, st, bModifiable), bRecordForUndo, restoreOldSelection: false);
	}

	private void ChangeTypeTextOfBox(long boxId, string st, bool bModifiable, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeTextAction(Host, boxId, bInstance: false, st, bModifiable), bRecordForUndo, restoreOldSelection: false);
	}

	private void SetKindOfCall(long boxId, KindOfCall kindOfCall, bool bRecordForUndo)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		Host.PerformAction((IUndoableAction)(object)new SetKindOfCallAction(Host, boxId, kindOfCall), bRecordForUndo, restoreOldSelection: false);
	}

	private void SetExtensibleInputs(long boxId, bool bContainsExtensibleInputs, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new SetExtensibleInputsAction(Host, boxId, bContainsExtensibleInputs), bRecordForUndo, restoreOldSelection: false);
	}

	private void ClearParameters(long boxId, bool bRecordForUndo, bool bParameters, bool bPreparedParameters)
	{
		Host.PerformAction((IUndoableAction)(object)new ClearParametersAction(Host, boxId, bParameters, bPreparedParameters), bRecordForUndo, restoreOldSelection: false);
	}

	private void AddParameter(long boxId, ICFCParameter parameter, bool bPreparedParameter, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new AddParameterAction(Host, boxId, parameter, bPreparedParameter), bRecordForUndo, restoreOldSelection: false);
	}

	private void ChangeParameterData(long boxId, ICFCParameter2 parameterToUpdate, ICFCParameter2 parameterNew, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeParameterDataAction(Host, parameterToUpdate, parameterNew), bRecordForUndo, restoreOldSelection: false);
	}

	private void ChangeParameterValue(long boxId, ICFCParameter2 parameterToUpdate, string stValue, bool bRecordForUndo)
	{
		Host.PerformAction((IUndoableAction)(object)new ChangeParameterAction(Host, (ICFCParameter)(object)parameterToUpdate, stValue), bRecordForUndo, restoreOldSelection: false);
	}

	internal void AdaptGlobalDisplayMode()
	{
		if (InlineMonitoring != null)
		{
			InlineMonitoring.Refill(Host, bRefillAlways: true);
			AdjustMonitoringArea();
		}
	}

	internal void AdaptOnlineMode()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		RebuildForcedValueCache();
		if (Host.OnlineState.OnlineApplication == Guid.Empty || (!_visible && _visibilityChangeNotificationEnabled))
		{
			if (InlineMonitoring != null)
			{
				InlineMonitoring.Refill(Host, bRefillAlways: true);
				InlineMonitoring.Changed -= OnInlineMonitoringChanged;
				InlineMonitoring.Dispose();
				InlineMonitoring = null;
				InvalidateAll();
				Validate();
				if (Host.OnlineState.OnlineApplication == Guid.Empty)
				{
					if (CFCPreparedParameterHandler.Instance.ClearedParameterElementIds.Any())
					{
						Host.AttemptToModify();
					}
					foreach (long clearedParameterElementId in CFCPreparedParameterHandler.Instance.ClearedParameterElementIds)
					{
						Host.PerformAction((IUndoableAction)(object)new ClearParametersAction(Host, clearedParameterElementId, bParameters: false, bPreparedParameters: true), recordForUndo: false, restoreOldSelection: false);
					}
					if (CFCPreparedParameterHandler.Instance.ParameterValues.Any())
					{
						Host.AttemptToModify();
					}
					ICFCParameter2 parameter = default(ICFCParameter2);
					foreach (KeyValuePair<long, object> parameterValue in CFCPreparedParameterHandler.Instance.ParameterValues)
					{
						ref ICFCParameter2 reference = ref parameter;
						ICFCItem obj = Host.ImplementationObject.Find(parameterValue.Key);
						reference = (ICFCParameter2)(object)((obj is ICFCParameter2) ? obj : null);
						ICFCItem owner = Common.GetOwner((ICFCItem)(object)parameter);
						ICFCElement4 val = (ICFCElement4)(object)((owner is ICFCElement4) ? owner : null);
						if (val == null)
						{
							continue;
						}
						ICFCParameter2 val2 = ((val.PreparedParameters != null) ? ((IEnumerable)val.PreparedParameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => ((ICFCParameter)p).Identifier.Equals(((ICFCParameter)parameter).Identifier, StringComparison.InvariantCultureIgnoreCase) && (int)p.Origin == 1) : null);
						if (val2 != null)
						{
							ChangeParameterValue(((ICFCItem)val).Id, val2, parameterValue.Value.ToString(), bRecordForUndo: false);
							continue;
						}
						ICFCParameter2 val3 = APEnvironment.CreateCFCParameter();
						((ICFCParameter)val3).Identifier = ((ICFCParameter)parameter).Identifier;
						((ICFCParameter)val3).Type = ((ICFCParameter)parameter).Type;
						if (parameterValue.Value != null)
						{
							((ICFCParameter)val3).Value = parameterValue.Value.ToString();
						}
						else
						{
							((ICFCParameter)val3).Value = string.Empty;
						}
						val3.Origin = (ParameterOrigin)1;
						AddParameter(((ICFCItem)val).Id, (ICFCParameter)(object)val3, bPreparedParameter: true, bRecordForUndo: false);
					}
					CFCPreparedParameterHandler.Instance.Clear();
				}
			}
		}
		else
		{
			if (InlineMonitoring == null)
			{
				InlineMonitoring = new InlineMonitoring(this, Host);
				InlineMonitoring.Changed += OnInlineMonitoringChanged;
			}
			InlineMonitoring.Refill(Host, bRefillAlways: true);
			AdjustMonitoringArea();
			IEnumerable<ICFCParameter2> allParameters = Host.ParameterImplementationObject.ParameterManager.GetAllParameters((ParameterOrigin)1);
			CFCPreparedParameterHandler.Instance.PreparedValuesPending = false;
			ICFCElement owningBox = default(ICFCElement);
			foreach (ICFCParameter2 item in allParameters)
			{
				ref ICFCElement reference2 = ref owningBox;
				ICFCItem owner2 = Common.GetOwner((ICFCItem)(object)item);
				reference2 = (ICFCElement)(object)((owner2 is ICFCElement) ? owner2 : null);
				if (owningBox != null && !CFCPreparedParameterHandler.Instance.ClearedParameterElementIds.Any((long p) => p == ((ICFCItem)owningBox).Id) && !string.IsNullOrEmpty(((ICFCText)/*isinst with value type is only supported in some contexts*/).Text))
				{
					CFCPreparedParameterHandler.Instance.AddParameterValue(((ICFCItem)item).Id, ((ICFCParameter)item).Value, ((ICFCItem)owningBox).Id);
				}
			}
		}
		Control.Invalidate();
	}

	public void GetSelection(out long position, out int length)
	{
		if (SelectedItems.Length != 0)
		{
			long num = SelectedItems[0];
			if (GetCellForItem(num) is CFCTextCell cFCTextCell)
			{
				position = PositionHelper.CombinePosition(num, (short)(cFCTextCell.SelectionStart & 0x7FFF));
				length = cFCTextCell.SelectionLength;
			}
			else
			{
				position = PositionHelper.CombinePosition(num, 0);
				length = 0;
			}
		}
		else
		{
			position = -1L;
			length = 0;
		}
	}

	public void Select(long position, int length)
	{
		GfxCell gfxCell = null;
		short nPositionOffset;
		try
		{
			BeginUpdate(structuralChanges: false);
			DeselectAll();
			PositionHelper.SplitPosition(position, out var nPositionId, out nPositionOffset);
			gfxCell = GetCellForItem(nPositionId);
			if (gfxCell != null)
			{
				gfxCell.Selected = true;
				Control.EnsureVisible(gfxCell);
				gfxCell.Focus();
				Control.Focus();
			}
		}
		finally
		{
			EndUpdate(structuralChanges: false);
		}
		if (gfxCell != null && gfxCell is CFCTextCell)
		{
			((CFCTextCell)gfxCell).BeginEdit(nPositionOffset, length);
		}
		AdjustMonitoringArea();
	}

	public IEnumerable<SourceRange> GetSelection()
	{
		long[] selectedItems = SelectedItems;
		foreach (long itemId in selectedItems)
		{
			if (GetCellForItem(itemId) is CFCTextCell cFCTextCell)
			{
				long num = PositionHelper.CombinePosition(itemId, (short)(cFCTextCell.SelectionStart & 0x7FFF));
				yield return new SourceRange(num, cFCTextCell.SelectionLength);
			}
			else
			{
				long num2 = PositionHelper.CombinePosition(itemId, 0);
				yield return new SourceRange(num2, 0);
			}
		}
	}

	public void Select(IEnumerable<SourceRange> selection)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		GfxCell gfxCell = null;
		try
		{
			BeginUpdate(structuralChanges: false);
			Control.BeginMultiSelection();
			DeselectAll();
			if (selection != null)
			{
				foreach (SourceRange item in selection)
				{
					PositionHelper.SplitPosition(item.Position, out var nPositionId, out var nPositionOffset);
					GfxCell cellForItem = GetCellForItem(nPositionId);
					if (cellForItem != null)
					{
						gfxCell = cellForItem;
						cellForItem.Selected = true;
						if (cellForItem is CFCTextCell)
						{
							Control.Focus();
							((CFCTextCell)cellForItem).BeginEdit(nPositionOffset, item.Length);
						}
					}
				}
			}
		}
		finally
		{
			EndUpdate(structuralChanges: false);
			Control.EndMultiSelection();
		}
		if (gfxCell != null)
		{
			Control.EnsureVisible(gfxCell);
			Control.Focus();
		}
	}

	internal IInputAssistantCategory[] GetInputAssistantCategories()
	{
		if (SelectedItems == null || SelectedItems.Length != 1)
		{
			return null;
		}
		long nItemId = SelectedItems[0];
		if (!(GetCellForItem(nItemId) is CFCCell cFCCell))
		{
			return null;
		}
		return cFCCell.InputAssistantCategories;
	}

	public void InputAssistantCompleted(string text)
	{
		if (SelectedItems != null && SelectedItems.Length == 1)
		{
			long nItemId = SelectedItems[0];
			if (GetCellForItem(nItemId) is CFCCell cFCCell)
			{
				cFCCell.InputAssistantCompleted(text);
			}
		}
	}

	private void OnConnected(object sender, CFCConnectedEventArgs e)
	{
		if (!Host.AttemptToModify())
		{
			return;
		}
		try
		{
			Host.BeginCompoundAction();
			EstablishConnection(e.SourcePin, e.DestinationPin, delegate(IUndoableAction action)
			{
				Host.PerformAction(action, recordForUndo: true, restoreOldSelection: true);
			});
			RefillConnectionColorTable(Common.GetAssociatedConnections(Host.ImplementationObject, e.SourcePin), bIncludeColorMapping: true);
			Invalidate(((ICFCItem)e.SourcePin).Id, bInclConnections: false);
			Invalidate(((ICFCItem)e.DestinationPin).Id, bInclConnections: false);
			Validate();
		}
		finally
		{
			Host.EndCompoundAction();
		}
	}

	internal void EstablishConnection(ICFCPin sourcePin, ICFCPin destinationPin, Action<IUndoableAction> action)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Expected O, but got Unknown
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		ICFCConnection val = null;
		foreach (ICFCItem item in (IEnumerable)Host.ImplementationObject.Items)
		{
			object obj = (object)item;
			ICFCConnection val2 = (ICFCConnection)((obj is ICFCConnection) ? obj : null);
			if (val2 != null && val2.DestinationPin == destinationPin)
			{
				val = val2;
				break;
			}
		}
		if (val != null)
		{
			action((IUndoableAction)(object)new RemoveAction(Host, new long[1] { ((ICFCItem)val).Id }, bAutoRemoveConnectedItems: true));
		}
		ICFCConnection val3 = APEnvironment.CreateCFCConnection();
		object owner = ((ICFCItem)sourcePin).OwningList.Owner;
		ICFCItem5 val4 = (ICFCItem5)((owner is ICFCItem5) ? owner : null);
		object owner2 = ((ICFCItem)destinationPin).OwningList.Owner;
		ICFCItem5 val5 = (ICFCItem5)((owner2 is ICFCItem5) ? owner2 : null);
		if (val4 != null && val4 is ICFCElement && val4.IsPartOfAGroup && val5 != null && val5 is ICFCElement && val5.IsPartOfAGroup && val4.ElementGroupId.Value == val5.ElementGroupId.Value && val3 is ICFCItem5)
		{
			((ICFCItem5)val3).ElementGroupId = val4.ElementGroupId;
		}
		if (((ICFCItem)sourcePin).OwningList.Owner is ICFCElement)
		{
			ICFCRoutingImplementationObject routingImplementationObject = Host.RoutingImplementationObject;
			object owner3 = ((ICFCItem)sourcePin).OwningList.Owner;
			Common.RemoveAllAssociatedConnectionsOutOfRoutingTable(routingImplementationObject, (ICFCElement)((owner3 is ICFCElement) ? owner3 : null));
		}
		Debug.Assert(val3 != null);
		val3.SourcePin = sourcePin;
		val3.DestinationPin = destinationPin;
		if (sourcePin != null)
		{
			Invalidate(((ICFCItem)sourcePin).Id, bInclConnections: false);
		}
		if (destinationPin != null)
		{
			Invalidate(((ICFCItem)destinationPin).Id, bInclConnections: false);
		}
		action((IUndoableAction)(object)new AddAction(Host, (ICFCItem)(object)val3, -1, bAlwaysAssignNewIds: false, assignPageId: true, (Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null));
	}

	private void SetDragDropEffects(DragEventArgs dea)
	{
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Invalid comparison between Unknown and I4
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Expected I4, but got Unknown
		//IL_094d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0954: Invalid comparison between Unknown and I4
		//IL_09ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_09f3: Invalid comparison between Unknown and I4
		//IL_095a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0961: Invalid comparison between Unknown and I4
		//IL_069d: Unknown result type (might be due to invalid IL or missing references)
		//IL_06a3: Invalid comparison between Unknown and I4
		//IL_06a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_06ad: Invalid comparison between Unknown and I4
		//IL_0739: Unknown result type (might be due to invalid IL or missing references)
		//IL_073f: Invalid comparison between Unknown and I4
		//IL_0812: Unknown result type (might be due to invalid IL or missing references)
		//IL_0862: Unknown result type (might be due to invalid IL or missing references)
		//IL_0868: Invalid comparison between Unknown and I4
		//IL_081b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0821: Invalid comparison between Unknown and I4
		//IL_06ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_06f6: Unknown result type (might be due to invalid IL or missing references)
		Point p = new Point(dea.X, dea.Y);
		Point pointControl = Control.PointToClient(p);
		Point point = Control.PointToCanvas(pointControl);
		Point point2 = SnapToGrid(point);
		ItemType val = Host.ToolBoxItemFromDataObject(dea.Data);
		dea.Effect = DragDropEffects.None;
		if ((int)val != 0 && (int)val != 1)
		{
			GfxCell cellAt = Control.GetCellAt(point2);
			switch (val - 2)
			{
			case 3:
			case 4:
			case 5:
			case 6:
			case 7:
			case 8:
			case 9:
			case 15:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point)))
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			case 1:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point) || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			case 2:
				if (cellAt == null && (Control.DanglingCellsArea == null || Control.DanglingCellsArea.Rectangle.Contains(point) || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			case 14:
				dea.Effect = DragDropEffects.Copy;
				break;
			case 10:
			case 11:
				if (cellAt != null)
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			case 12:
				if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(Control.DanglingCellsArea.Rectangle.Right, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			case 13:
				if (cellAt == null && (Control.DanglingCellsArea == null || new Rectangle(0, Control.DanglingCellsArea.Rectangle.Top, _pageMarginWidth, Control.DanglingCellsArea.Rectangle.Height).Contains(point)))
				{
					dea.Effect = DragDropEffects.Copy;
				}
				break;
			}
			if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length != 1)
			{
				dea.Effect = DragDropEffects.None;
			}
		}
		else
		{
			if (dea.Data.GetDataPresent(typeof(LList<GfxCell>)))
			{
				dea.Effect = DragDropEffects.Move;
				LList<GfxCell> lList = (LList<GfxCell>)dea.Data.GetData(typeof(LList<GfxCell>));
				Debug.Assert(lList != null);
				if (!Control.SetDanglingCells(lList.ToArray(), point2))
				{
					dea.Effect = DragDropEffects.None;
				}
				if (!s_dndSnapToX && !s_inOrOutputInMargin)
				{
					return;
				}
				bool flag = false;
				{
					foreach (GfxCell cell in Control.Cells)
					{
						foreach (GfxCell item in lList)
						{
							Rectangle rect = new Rectangle(item.AbsoluteBounds.X + point2.X, item.AbsoluteBounds.Y + point2.Y, item.Width, item.Height);
							if (s_inOrOutputInMargin)
							{
								if (cell == item || !cell.Bounds.IntersectsWith(rect))
								{
									continue;
								}
								bool flag2 = false;
								foreach (GfxCell selectedCell in Control.SelectedCells)
								{
									if (selectedCell.AbsoluteBounds.IntersectsWith(rect))
									{
										flag2 = true;
									}
								}
								if (!flag2)
								{
									dea.Effect = DragDropEffects.None;
									flag = false;
									break;
								}
							}
							else if (cell != item && cell.Bounds.IntersectsWith(rect))
							{
								dea.Effect = DragDropEffects.None;
								flag = false;
								break;
							}
						}
						if (flag)
						{
							break;
						}
					}
					return;
				}
			}
			if (dea.Data.GetDataPresent(typeof(CFCPinCell)))
			{
				_ = s_dndBeginDragObjectGuid;
				if (s_dndBeginDragObjectGuid != Host.ObjectGuid)
				{
					return;
				}
				bool flag3 = System.Windows.Forms.Control.ModifierKeys.HasFlag(Keys.Control);
				CFCPinCell cFCPinCell = (CFCPinCell)dea.Data.GetData(typeof(CFCPinCell));
				Debug.Assert(cFCPinCell != null);
				Point absoluteLocation = cFCPinCell.AbsoluteLocation;
				Point ptEnd = point2;
				absoluteLocation.Offset(GridSize / 2, GridSize / 2);
				ptEnd.Offset(GridSize / 2, GridSize / 2);
				if (!flag3)
				{
					Control.DrawRubberbandLine(absoluteLocation, ptEnd);
				}
				else
				{
					Control.EraseRubberbandLine();
				}
				GfxCell cellAt2 = Control.GetCellAt(point2);
				bool flag4 = false;
				bool flag5 = false;
				if (cellAt2 != null)
				{
					if (cellAt2 is CFCPinCell)
					{
						CFCPinCell cFCPinCell2 = (CFCPinCell)cellAt2;
						Debug.Assert(cFCPinCell2 != null);
						ICFCItem obj = Host.ImplementationObject.Find(cFCPinCell.ItemId);
						ICFCPin val2 = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
						ICFCItem obj2 = Host.ImplementationObject.Find(cFCPinCell2.ItemId);
						ICFCPin val3 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
						Debug.Assert(val2 != null);
						Debug.Assert(val3 != null);
						Common.IsConnected(Host.ImplementationObject, val2);
						if ((((int)val2.Direction == 1) ^ ((int)val3.Direction == 1)) && !flag3)
						{
							flag4 = true;
						}
						else if (cFCPinCell2.Parent == cFCPinCell.Parent && flag3 && Common.IsConnected(Host.ImplementationObject, val2) && val2.Direction == val3.Direction)
						{
							flag5 = true;
						}
					}
					else if (cellAt2 is CFCBasicElementCell)
					{
						ICFCItem obj3 = Host.ImplementationObject.Find(cFCPinCell.ItemId);
						ICFCItem obj4 = ((obj3 is ICFCPin) ? obj3 : null);
						Debug.Assert(obj4 != null);
						ICFCPin val4 = (((int)((ICFCPin)obj4).Direction != 1) ? Common.GetFreeOutput(Host.ImplementationObject, (ICFCElement)/*isinst with value type is only supported in some contexts*/) : Common.GetFreeInput(Host.ImplementationObject, (ICFCElement)/*isinst with value type is only supported in some contexts*/));
						if (val4 != null)
						{
							flag4 = true;
						}
						if (cFCPinCell.Parent == cellAt2 && flag4)
						{
							flag4 = false;
						}
					}
				}
				else if (Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1)
				{
					ICFCItem obj5 = Host.ImplementationObject.Find(cFCPinCell.ItemId);
					ICFCPin val5 = (ICFCPin)(object)((obj5 is ICFCPin) ? obj5 : null);
					if (val5 != null && ((int)val5.Direction == 0 || (int)val5.Direction == 2))
					{
						if (new Rectangle(0, 3 * GridSize, _pageMarginWidth, _pageSize.Height - 3 * GridSize).Contains(point))
						{
							flag4 = true;
						}
					}
					else if (val5 != null && (int)val5.Direction == 1 && new Rectangle(_pageSize.Width - _pageMarginWidth, 3 * GridSize, _pageMarginWidth, _pageSize.Height - 3 * GridSize).Contains(point))
					{
						flag4 = true;
					}
				}
				if (flag4)
				{
					dea.Effect = DragDropEffects.Link;
				}
				else if (flag5)
				{
					dea.Effect = DragDropEffects.Move;
				}
				else
				{
					dea.Effect = DragDropEffects.None;
				}
			}
			else
			{
				if (!dea.Data.GetDataPresent(typeof(string)))
				{
					return;
				}
				GfxCell cellAt3 = Control.GetCellAt(point2);
				string text = (string)dea.Data.GetData(typeof(string));
				IType type = null;
				string variableToDeclare = Common.GetVariableToDeclare(text, out type);
				if (!string.IsNullOrEmpty(variableToDeclare) && type == null)
				{
					IScanner val6 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
					IToken val7 = default(IToken);
					if ((int)val6.GetNext(ref val7) == 15 || (int)val6.GetNext(ref val7) != 21)
					{
						dea.Effect = DragDropEffects.None;
					}
					else if (cellAt3 is CFCSynEdTextCell)
					{
						CFCSynEdTextCell cFCSynEdTextCell = cellAt3 as CFCSynEdTextCell;
						if (cFCSynEdTextCell.Parent is CFCInputElementCell || cFCSynEdTextCell.Parent is CFCOutputElementCell)
						{
							dea.Effect = DragDropEffects.Copy;
						}
					}
					else if (cellAt3 is CFCInputElementCell || cellAt3 is CFCOutputElementCell || cellAt3 is CFCPinCell)
					{
						dea.Effect = DragDropEffects.Copy;
					}
					else
					{
						dea.Effect = DragDropEffects.None;
					}
				}
				else if (!string.IsNullOrEmpty(variableToDeclare) && cellAt3 is CFCPinCell)
				{
					dea.Effect = DragDropEffects.Copy;
				}
				else if (type != null)
				{
					if ((int)type.Class == 28 && cellAt3 == null)
					{
						dea.Effect = DragDropEffects.Copy;
					}
					else
					{
						dea.Effect = DragDropEffects.None;
					}
				}
				else
				{
					dea.Effect = DragDropEffects.None;
				}
			}
		}
	}

	internal void HandleCurrentStatementChanged(long currentPositionId)
	{
		CurrentPositionId = currentPositionId;
		Control.Repaint();
	}

	private void ProcessMouseHover()
	{
		//IL_020a: Unknown result type (might be due to invalid IL or missing references)
		//IL_022a: Expected O, but got Unknown
		//IL_023b: Unknown result type (might be due to invalid IL or missing references)
		//IL_025b: Expected O, but got Unknown
		bool flag = false;
		try
		{
			Point mousePosition = System.Windows.Forms.Control.MousePosition;
			mousePosition.Y += Control.VerticalScroll.Value;
			mousePosition.X += Control.HorizontalScroll.Value;
			Point pointControl = Control.PointToClient(System.Windows.Forms.Control.MousePosition);
			Point pt = Control.PointToClient(mousePosition);
			Point pointCanvas = Control.PointToCanvas(pointControl);
			CFCCell cFCCell = Control.GetCellAt(pointCanvas) as CFCCell;
			string text = string.Empty;
			if (ExplicitRoutingButtonBounds.Contains(pt))
			{
				text = string.Format(Strings.CollisionsDetectedText, _routingTable.GetCollisionConnectionIds().Count().ToString());
				_toolTipRectangle = new Rectangle(pointControl.X, pointControl.Y, 0, 0);
				flag = true;
			}
			else if (cFCCell == null)
			{
				if (InlineMonitoring != null)
				{
					WatchBox watchBoxAt = InlineMonitoring.GetWatchBoxAt(pointCanvas);
					if (watchBoxAt != null)
					{
						text = APEnvironment.CreateToolTipService().CreateWatchBoxToolTip(watchBoxAt.OnlineVarRef, watchBoxAt.VarRef, watchBoxAt.IsShortened ? watchBoxAt.ValueString : null);
						if (text != string.Empty)
						{
							_toolTipRectangle = new Rectangle(Control.PointToControl(watchBoxAt.Location).X, Control.PointToControl(watchBoxAt.Location).Y, watchBoxAt.Size.Width, watchBoxAt.Size.Height);
							flag = true;
						}
					}
				}
			}
			else
			{
				ICFCItem val = Host.ImplementationObject.Find(cFCCell.ItemId);
				if (val == null)
				{
					return;
				}
				IPreCompileContext precompileContext = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
				if (precompileContext == null)
				{
					return;
				}
				ItemInfo itemInfo = null;
				if (val is ICFCPin)
				{
					itemInfo = Common.GetItemInfoForPin(precompileContext, (ICFCPin)val, Host.ObjectGuid, Host.ProjectHandle);
				}
				else if (val is ICFCText)
				{
					itemInfo = Common.GetItemInfoForText(precompileContext, (ICFCText)val, Host.ObjectGuid, Host.ProjectHandle);
				}
				if (!flag && Host is CFCEditor && (Host as CFCEditor).MessageIndicationController.MessageIndications.Count > 0 && val.OwningList != null && val.OwningList.Owner != null)
				{
					object owner = val.OwningList.Owner;
					ICFCItem val2 = (ICFCItem)((owner is ICFCItem) ? owner : null);
					if (val2 != null)
					{
						MessageIndication messageIndication = (Host as CFCEditor).MessageIndicationController.GetMessageIndication(val2.Id);
						if (messageIndication != null)
						{
							_toolTipRectangle = Control.RectangleToControl(cFCCell.AbsoluteBounds);
							text = messageIndication.Text;
							flag = true;
						}
					}
				}
				if (itemInfo != null && !flag)
				{
					_toolTipRectangle = Control.RectangleToControl(cFCCell.AbsoluteBounds);
					text = itemInfo.Info;
					flag = true;
				}
			}
			if (flag)
			{
				_toolTip.Show(text, Control, _toolTipRectangle.Right, _toolTipRectangle.Bottom + 16);
			}
		}
		catch
		{
		}
		finally
		{
			if (!flag)
			{
				_toolTip.Hide(Control);
				_toolTipRectangle = Rectangle.Empty;
			}
		}
	}

	private void SelectConnectedOutputPinSinkConnectionMark()
	{
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		_updateCount = 0;
		ICFCElement val = null;
		if (val == null)
		{
			long[] selectedItems = SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val2 = Host.ImplementationObject.Find(num);
				if (!(val2 is ICFCElement) || !ConnectionMarkExecutor.Is())
				{
					continue;
				}
				ICFCElement val3 = (ICFCElement)(object)((val2 is ICFCElement) ? val2 : null);
				if (val3.Outputs.Count > 0)
				{
					if (val != null)
					{
						val = null;
						break;
					}
					val = val3;
				}
			}
		}
		if (val == null)
		{
			return;
		}
		string text = ((ICFCText)val.Texts[0]).Text;
		bool ambiguous;
		ICFCItem sourceConnectionMark = (ICFCItem)(object)Common.GetSourceConnectionMark(Host.ImplementationObject, text, null, out ambiguous);
		if (sourceConnectionMark == null)
		{
			return;
		}
		ICFCElement2 val4 = (ICFCElement2)(object)((sourceConnectionMark is ICFCElement2) ? sourceConnectionMark : null);
		Debug.Assert(val4 != null);
		if (Host.SelectedPageIds == null)
		{
			GfxCell cellForItem = GetCellForItem(((ICFCItem)val4).Id);
			Debug.Assert(cellForItem != null);
			cellForItem.Selected = true;
			Control.EnsureVisible(cellForItem);
			return;
		}
		Host.SelectedPageIds = new long[1] { val4.OwningPageId };
		GfxCell cellForItem2 = GetCellForItem(((ICFCItem)val4).Id);
		if (cellForItem2 != null)
		{
			DeselectAll();
			cellForItem2.Selected = true;
			Control.EnsureVisible(cellForItem2);
		}
	}

	private void SelectConnectedInputPinsSourceConnectionMark()
	{
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		_updateCount = 0;
		ICFCElement val = null;
		if (val == null)
		{
			long[] selectedItems = SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val2 = Host.ImplementationObject.Find(num);
				if (!(val2 is ICFCElement) || !ConnectionMarkExecutor.Is())
				{
					continue;
				}
				ICFCElement val3 = (ICFCElement)(object)((val2 is ICFCElement) ? val2 : null);
				if (val3.Inputs.Count > 0)
				{
					if (val != null)
					{
						val = null;
						break;
					}
					val = val3;
				}
			}
		}
		if (val == null)
		{
			return;
		}
		string text = ((ICFCText)val.Texts[0]).Text;
		bool flag = true;
		bool flag2 = true;
		foreach (ICFCItem sinkConnectionMark in Common.GetSinkConnectionMarks(Host.ImplementationObject, text))
		{
			ICFCElement2 val4 = (ICFCElement2)(object)((sinkConnectionMark is ICFCElement2) ? sinkConnectionMark : null);
			Debug.Assert(val4 != null);
			if (flag)
			{
				DeselectAll();
				flag = false;
			}
			if (Host.SelectedPageIds == null)
			{
				GfxCell cellForItem = GetCellForItem(((ICFCItem)val4).Id);
				Debug.Assert(cellForItem != null);
				cellForItem.Selected = true;
				if (flag2)
				{
					Control.EnsureVisible(cellForItem);
				}
			}
			else if (flag2)
			{
				Host.SelectedPageIds = new long[1] { val4.OwningPageId };
				GfxCell cellForItem2 = GetCellForItem(((ICFCItem)val4).Id);
				if (cellForItem2 != null)
				{
					cellForItem2.Selected = true;
					Control.EnsureVisible(cellForItem2);
				}
			}
			flag2 = false;
		}
	}

	private string GetConnectedPinText(ICFCPin pin)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0114: Unknown result type (might be due to invalid IL or missing references)
		//IL_013b: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0081: Invalid comparison between Unknown and I4
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0175: Unknown result type (might be due to invalid IL or missing references)
		//IL_0192: Unknown result type (might be due to invalid IL or missing references)
		//IL_00da: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		string result = string.Empty;
		if (((ICFCItem)pin).OwningList.Owner is ICFCElement)
		{
			ICFCElement val = (ICFCElement)((ICFCItem)pin).OwningList.Owner;
			Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
			if (guid == APEnvironment.CFCBoxElementTypeGuid)
			{
				string arg = string.Empty;
				if ((int)pin.Direction == 0)
				{
					arg = ((ICFCText)val.Texts[val.Inputs.IndexOf((ICFCItem)(object)pin)]).Text;
				}
				else if ((int)pin.Direction == 1)
				{
					arg = ((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.IndexOf((ICFCItem)(object)pin)]).Text;
				}
				result = $"{((ICFCText)val.Texts[val.Inputs.Count + val.Outputs.Count + 1]).Text}.{arg}";
			}
			else if (guid == APEnvironment.CFCComposerElementTypeGuid)
			{
				string text = ((ICFCText)val.Texts[val.Inputs.IndexOf((ICFCItem)(object)pin)]).Text;
				result = $"{((ICFCText)val.Texts[val.Inputs.Count]).Text}.{text}";
			}
			else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
			{
				string text2 = ((ICFCText)val.Texts[val.Outputs.IndexOf((ICFCItem)(object)pin) + 1]).Text;
				result = $"{((ICFCText)val.Texts[0]).Text}.{text2}";
			}
			else
			{
				result = ((ICFCText)val.Texts[0]).Text;
			}
		}
		return result;
	}

	private void SelectConnectedInputPins()
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Invalid comparison between Unknown and I4
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Expected O, but got Unknown
		ICFCPin val = null;
		long[] selectedItems = SelectedItems;
		foreach (long num in selectedItems)
		{
			ICFCItem val2 = Host.ImplementationObject.Find(num);
			if (val2 is ICFCPin && (int)((ICFCPin)val2).Direction == 1)
			{
				if (val != null)
				{
					val = null;
					break;
				}
				val = (ICFCPin)val2;
			}
		}
		if (val == null)
		{
			return;
		}
		IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(Host.ImplementationObject, val);
		if (associatedConnections == null || associatedConnections.Count <= 0)
		{
			return;
		}
		Control.BeginMultiSelection();
		DeselectAll();
		for (int j = 0; j < associatedConnections.Count; j++)
		{
			GfxCell cellForItem = GetCellForItem(associatedConnections[j].DestinationPinId);
			Debug.Assert(cellForItem != null);
			cellForItem.Selected = true;
			if (j == 0)
			{
				Control.EnsureVisible(cellForItem);
			}
		}
		Control.EndMultiSelection();
	}

	private void SelectConnectedOutputPins()
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Invalid comparison between Unknown and I4
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Expected O, but got Unknown
		ICFCPin val = null;
		long[] selectedItems = SelectedItems;
		foreach (long num in selectedItems)
		{
			ICFCItem val2 = Host.ImplementationObject.Find(num);
			if (val2 is ICFCPin && ((int)((ICFCPin)val2).Direction == 0 || (int)((ICFCPin)val2).Direction == 2))
			{
				if (val != null)
				{
					val = null;
					break;
				}
				val = (ICFCPin)val2;
			}
		}
		if (val != null)
		{
			IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(Host.ImplementationObject, val);
			if (associatedConnections != null && associatedConnections.Count > 0)
			{
				DeselectAll();
				GfxCell cellForItem = GetCellForItem(associatedConnections[0].SourcePinId);
				Debug.Assert(cellForItem != null);
				cellForItem.Selected = true;
				Control.EnsureVisible(cellForItem);
			}
		}
	}

	internal void SetVisible(bool visible)
	{
		_visible = visible;
	}

	internal void EnableVisibilityChangedNotification()
	{
		_visibilityChangeNotificationEnabled = true;
	}

	internal void HandlePageAttributesChanged()
	{
	}

	private CommandBarContextMenu CreateAutoRoutingContextMenu(int invisibleCollisions)
	{
		if (InlineMonitoring == null)
		{
			CommandBarContextMenu commandBarContextMenu = new CommandBarContextMenu();
			commandBarContextMenu.Items.AddButton(Strings.ExplictRoutingCommand_Name, OnAutoRoutingContextMenuClickRouting);
			commandBarContextMenu.Items.AddButton(Strings.ShowNextCollisionText, OnAutoRoutingContextMenuClickShowNextCollision).IsEnabled = invisibleCollisions > 0;
			return commandBarContextMenu;
		}
		return null;
	}

	private void OnAutoRoutingContextMenuClickRouting(object sender, EventArgs e)
	{
		DoExplictRouting();
	}

	private void DoExplictRouting()
	{
		if (Host is CFCEditor)
		{
			((CFCEditor)Host).ExplicitRouting();
		}
	}

	internal int GetCollisionsInElementGroups()
	{
		int num = 0;
		if (_routingTable != null)
		{
			foreach (long collisionConnectionId in _routingTable.GetCollisionConnectionIds())
			{
				ICFCItem obj = Host.ImplementationObject.Find(collisionConnectionId);
				ICFCItem5 val = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
				if (val != null && val.IsPartOfAGroup)
				{
					num++;
				}
			}
		}
		return num;
	}

	private void OnAutoRoutingContextMenuClickShowNextCollision(object sender, EventArgs e)
	{
		ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
		if (_nCollisionIndex >= _collisionIds.Count())
		{
			_nCollisionIndex = 0;
		}
		Control.DeselectAll();
		long num = _collisionIds[_nCollisionIndex];
		ICFCItem obj = reducedImplementationObject.Find(num);
		ICFCConnection val = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
		GfxCell cellForItem = GetCellForItem(val.SourcePinId);
		if (cellForItem != null)
		{
			cellForItem.Selected = true;
			cellForItem.Focus();
			Control.EnsureVisible(cellForItem);
		}
		cellForItem = GetCellForItem(val.DestinationPinId);
		if (cellForItem != null)
		{
			cellForItem.Selected = true;
			cellForItem.Focus();
			Control.EnsureVisible(cellForItem);
		}
		_nCollisionIndex++;
	}

	internal void RefillConnectionColorTable(IList<ICFCConnection> connectionsList, bool bIncludeColorMapping)
	{
		//IL_029c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0328: Unknown result type (might be due to invalid IL or missing references)
		//IL_022c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0249: Unknown result type (might be due to invalid IL or missing references)
		bool flag = true;
		if (_connectionColorTable == null)
		{
			_connectionColorTable = new Hashtable();
		}
		if (bIncludeColorMapping && (_lineColors == null || _lineColors.Count == 0))
		{
			if (_connectionColorTable.Count <= 0)
			{
				return;
			}
			foreach (GfxCell item in _cells.Values.Where((IGfxCell p) => p is CFCPinCell))
			{
				CFCPinCell cFCPinCell = item as CFCPinCell;
				if (cFCPinCell.Pen.Color != Color.Black)
				{
					cFCPinCell.Pen = new Pen(Color.Black);
				}
			}
			_connectionColorTable.Clear();
			return;
		}
		if (connectionsList == null)
		{
			flag = false;
			_connectionColorTable = new Hashtable();
			connectionsList = ((IEnumerable)Host.ImplementationObject.Items).OfType<ICFCConnection>().ToList();
		}
		ICFCPin val = null;
		IPreCompileContext precompileContext = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
		string pOUName = Common.GetPOUName(Host.ProjectHandle, Host.ObjectGuid);
		foreach (ICFCConnection connections in connectionsList)
		{
			Pen pen = null;
			TypeClass? val2 = null;
			if (bIncludeColorMapping)
			{
				val = (ICFCPin)((connections.SourcePin == null) ? ((object)/*isinst with value type is only supported in some contexts*/) : ((object)connections.SourcePin));
				if (flag && _connectionColorTable.ContainsKey(((ICFCItem)connections).Id))
				{
					_connectionColorTable.Remove(((ICFCItem)connections).Id);
				}
				try
				{
					if (val != null)
					{
						ICFCText textForPin = Common.GetTextForPin(val);
						ICFCItem5 val3 = (ICFCItem5)((val != null && ((ICFCItem)val).OwningList != null) ? /*isinst with value type is only supported in some contexts*/: null);
						ItemInfo itemInfoForPin = Common.GetItemInfoForPin(precompileContext, val, Host.ObjectGuid, Host.ProjectHandle);
						val2 = ((itemInfoForPin != null && itemInfoForPin.Type != null) ? new TypeClass?(itemInfoForPin.Type.Class) : ((val3 == null || !(val3 is ICFCElement) || !((ICFCElement)val3).HasEnEno || textForPin == null || !(textForPin.Text.ToLowerInvariant() == "eno")) ? Common.GetTypeClass(Host, precompileContext, connections, pOUName) : new TypeClass?((TypeClass)0)));
					}
				}
				catch (Exception)
				{
				}
			}
			if (!(connections is ICFCModification) || !((ICFCModification)connections).IsModified)
			{
				pen = ((!val2.HasValue) ? new Pen(Color.Black) : ((!_lineColors.TryGetValue(val2.Value, out var value)) ? new Pen(Color.Black) : new Pen(value)));
			}
			else
			{
				ICFCModification val4 = (ICFCModification)(object)((connections is ICFCModification) ? connections : null);
				if (val4 != null)
				{
					if (val4.Accepted)
					{
						pen = new Pen(Color.Gold);
					}
					else if (val4.Added)
					{
						pen = new Pen(Color.Green);
					}
					else if (val4.Changed)
					{
						pen = new Pen(Color.Red);
					}
					else if (val4.Deleted)
					{
						pen = new Pen(Color.Blue);
					}
				}
			}
			CFCPinCell cFCPinCell2 = GetCellForItem(connections.SourcePinId) as CFCPinCell;
			CFCPinCell cFCPinCell3 = GetCellForItem(connections.DestinationPinId) as CFCPinCell;
			if (cFCPinCell2 != null && cFCPinCell3 != null)
			{
				if (InlineMonitoring != null)
				{
					if (cFCPinCell2.Pen != null && cFCPinCell2.Pen != Common.PEN_MONITORING_BOOL_FALSE && cFCPinCell2.Pen != Common.PEN_MONITORING_BOOL_TRUE && cFCPinCell3.Pen != null && cFCPinCell3.Pen != Common.PEN_MONITORING_BOOL_FALSE && cFCPinCell3.Pen != Common.PEN_MONITORING_BOOL_TRUE)
					{
						if (cFCPinCell2.Pen.Color != pen.Color)
						{
							cFCPinCell2.Pen = pen;
						}
						if (cFCPinCell3.Pen.Color != pen.Color)
						{
							cFCPinCell3.Pen = pen;
						}
					}
				}
				else
				{
					if (cFCPinCell2.Pen.Color != pen.Color)
					{
						cFCPinCell2.Pen = pen;
					}
					if (cFCPinCell3.Pen.Color != pen.Color)
					{
						cFCPinCell3.Pen = pen;
					}
				}
			}
			_connectionColorTable.Add(((ICFCItem)connections).Id, pen);
		}
		Control.Repaint();
		_bRefreshColors = false;
	}

	public void ClearControlPoints()
	{
		ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
		ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
		if (val != null && Host.AttemptToModify())
		{
			Host.PerformAction((IUndoableAction)(object)new ClearControlpointsAction(Host, val.RoutingPaths, val), recordForUndo: true, restoreOldSelection: false);
		}
	}

	public void ExplicitRouting()
	{
		if (!(Host.GetReducedImplementationObject(includePage: true) is ICFCRoutingImplementationObject) || !Host.AttemptToModify())
		{
			return;
		}
		int collisionsInElementGroups = GetCollisionsInElementGroups();
		if (collisionsInElementGroups > 0)
		{
			if (collisionsInElementGroups == 1)
			{
				APEnvironment.MessageService.Error(string.Format(Strings.ErrorCollisionInGroupSingle, GetCollisionsInElementGroups()), "ErrorCollisionInGroupSingle", new object[0]);
			}
			else
			{
				APEnvironment.MessageService.Error(string.Format(Strings.ErrorCollisionInGroupMultiple, GetCollisionsInElementGroups()), "ErrorCollisionInGroupMultiple", new object[0]);
			}
		}
		Cursor.Current = Cursors.WaitCursor;
		Host.PerformAction((IUndoableAction)(object)new ExplicitRoutingAction(Host, Host.RoutingImplementationObject.RoutingPaths, Host.RoutingImplementationObject), recordForUndo: true, restoreOldSelection: false);
		Cursor.Current = Cursors.Default;
	}

	void ICFCViewModel.ChangeText(long itemId, string newText, bool newModifiable)
	{
		ChangeTextAction action = new ChangeTextAction(Host, itemId, newText, newModifiable);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.ChangeText(long boxId, bool instance, string newText, bool newModifiable)
	{
		ChangeTextAction action = new ChangeTextAction(Host, boxId, instance, newText, newModifiable);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
		if (!instance)
		{
			HandleBoxTypeChanged(boxId);
		}
	}

	void ICFCViewModel.ChangeText(long boxId, int index, bool input, string newText, bool newModifiable)
	{
		ChangeTextAction action = new ChangeTextAction(Host, boxId, index, input, newText, newModifiable);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.Remove(long[] itemIds, bool autoRemoveConnectedItems)
	{
		RemoveAction action = new RemoveAction(Host, itemIds, autoRemoveConnectedItems);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.RemovePinFromComplexElement(long elementId, int index, bool input)
	{
		RemovePinFromComplexElementAction action = new RemovePinFromComplexElementAction(Host, elementId, index, input);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	long? ICFCViewModel.Create(ItemType type, Point pointCanvas, out ICFCText primaryText)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		Point pointControl = Control.PointToControl(pointCanvas);
		return InsertNewObject(type, pointControl, out primaryText);
	}

	void ICFCViewModel.Insert(ICFCItem item, int index, bool alwaysAssignNewIds)
	{
		ICFCConnectionPathTable routingTable = ((Host.RoutingImplementationObject != null) ? Host.RoutingImplementationObject.RoutingPaths : null);
		AddAction action = new AddAction(Host, item, index, alwaysAssignNewIds, assignPageId: false, routingTable);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.TopologicalInsert(ICFCItem item, bool alwaysAssignNewIds)
	{
		TopologicalInsertAction action = new TopologicalInsertAction(Host, item, alwaysAssignNewIds);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.AddPinToComplexElement(long elementId, int index, PinDirection direction)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		AddPinToComplexElementAction action = new AddPinToComplexElementAction(Host, elementId, index, direction);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.Move(long[] itemIds, Point offset)
	{
		MoveAction action = new MoveAction(Host, itemIds, offset);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.Negate(long[] itemIds)
	{
		NegateAction action = new NegateAction(Host, itemIds);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.EnEno(long[] itemIds)
	{
		EnEnoAction action = new EnEnoAction(Host, itemIds);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.SetResetRef(long itemId, SetResetRef setResetRef)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		SetResetRefAction action = new SetResetRefAction(Host, itemId, setResetRef);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.ChangeParameter(long parameterId, string newValue)
	{
		ICFCItem obj = Host.ImplementationObject.Find(parameterId);
		ICFCParameter parameter = (ICFCParameter)(object)((obj is ICFCParameter) ? obj : null);
		ChangeParameterAction action = new ChangeParameterAction(Host, parameter, newValue);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.UnlockConnections(long[] connectionIds)
	{
		List<ICFCConnection> list = new List<ICFCConnection>();
		if (connectionIds != null)
		{
			foreach (long num in connectionIds)
			{
				ICFCItem obj = Host.ImplementationObject.Find(num);
				ICFCConnection val = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
				if (val != null)
				{
					list.Add(val);
				}
			}
		}
		UnlockConnections(list);
	}

	internal void UnlockConnections(IEnumerable<ICFCConnection> selectedConnections)
	{
		ICFCRoutingConnection[] connections = Host.RoutingImplementationObject.RoutingPaths.GetConnections((Host.SelectedPageIds != null && Host.SelectedPageIds.Length == 1) ? new long?(Host.SelectedPageIds[0]) : null);
		LList<ICFCRoutingConnection2> lList = new LList<ICFCRoutingConnection2>();
		foreach (ICFCConnection selectedConnection in selectedConnections)
		{
			ICFCRoutingConnection obj = connections.FirstOrDefault((ICFCRoutingConnection p) => p.ConnectionId == ((ICFCItem)selectedConnection).Id);
			ICFCRoutingConnection2 val = (ICFCRoutingConnection2)(object)((obj is ICFCRoutingConnection2) ? obj : null);
			if (val != null && val.IsLocked)
			{
				lList.Add(val);
			}
		}
		Host.PerformAction((IUndoableAction)(object)new UnlockConnectionsAction(Host, lList), recordForUndo: true, restoreOldSelection: true);
	}

	internal IEnumerable<ICFCConnection> GetSelectedConnections()
	{
		long[] selectedItems = SelectedItems;
		if (selectedItems == null || !selectedItems.Any())
		{
			yield break;
		}
		new LList<ICFCConnection>();
		long[] array = selectedItems;
		foreach (long num in array)
		{
			ICFCItem obj = Host.ImplementationObject.Find(num);
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val == null)
			{
				continue;
			}
			foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(Host.ImplementationObject, val))
			{
				yield return associatedConnection;
			}
		}
	}

	void ICFCViewModel.MoveUp(long[] itemIds)
	{
		MoveUpAction action = new MoveUpAction(Host, itemIds, -1L);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.MoveDown(long[] itemIds)
	{
		MoveDownAction action = new MoveDownAction(Host, itemIds, -1L);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.SendToFront(long[] itemIds)
	{
		SendToFrontAction action = new SendToFrontAction(Host, itemIds, -1L);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.SendToBack(long[] itemIds)
	{
		SendToBackAction action = new SendToBackAction(Host, itemIds, -1L);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.SetExecutionOrder(long itemId, int newOrder)
	{
		SetExecutionOrderAction action = new SetExecutionOrderAction(Host, itemId, newOrder, -1L);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.Group(long[] itemIds)
	{
		CreateElementGroupAction action = new CreateElementGroupAction(Host, itemIds);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.Ungroup(Guid groupId)
	{
		Host.SelectedGroup = groupId;
		UngroupElementsAction action = new UngroupElementsAction(Host);
		Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
	}

	void ICFCViewModel.CreateControlPoint(Point pointCanvas)
	{
		Point pointGrid = PixelToGrid(pointCanvas);
		CreateControlPoint(pointGrid);
	}

	void ICFCViewModel.RemoveControlPoint(Point pointCanvas)
	{
		Point pointGrid = PixelToGrid(pointCanvas);
		RemoveControlPoint(pointGrid);
	}

	internal void CreateControlPoint(Point pointGrid)
	{
		if (Host.AttemptToModify())
		{
			ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
			ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
			if (val != null)
			{
				IEnumerable<long> connectionIds = RoutingTable.GetConnectionIds(pointGrid.X, pointGrid.Y);
				Host.PerformAction((IUndoableAction)(object)new CreateControlpointAction(Host, val, connectionIds, pointGrid), recordForUndo: true, restoreOldSelection: false);
				SelectConnection(pointGrid);
			}
		}
	}

	internal void RemoveControlPoint(Point pointGrid)
	{
		if (Host.AttemptToModify())
		{
			ICFCImplementationObject reducedImplementationObject = Host.GetReducedImplementationObject(includePage: false);
			ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
			if (val != null)
			{
				IEnumerable<long> connectionIds = RoutingTable.GetConnectionIds(pointGrid.X, pointGrid.Y);
				Host.PerformAction((IUndoableAction)(object)new RemoveControlpointAction(Host, val, RoutingTable, connectionIds, pointGrid), recordForUndo: true, restoreOldSelection: false);
				SelectConnection(pointGrid);
			}
		}
	}

	void ICFCViewModel.MoveConnectionLine(Point pointCanvasFrom, Point pointCanvasTo)
	{
		Point point = PixelToGrid(pointCanvasFrom);
		Point pointGrid = PixelToGrid(pointCanvasTo);
		ICFCRoutingImplementationObject routingImplementationObject = Host.RoutingImplementationObject;
		ICFCConnectionPathTable val = ((routingImplementationObject != null) ? routingImplementationObject.RoutingPaths : null);
		ICFCLineSegment val2 = ((val != null) ? val.GetLineSegment(point) : null);
		if (val2 != null)
		{
			MoveConnectionLineAction action = new MoveConnectionLineAction(Host, val2, routingImplementationObject, pointGrid, _routingTable, this);
			Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
		}
	}

	protected virtual void OnRoutingDone(CFCRoutingEventArgs e)
	{
		if (this.RoutingDone != null)
		{
			this.RoutingDone(this, e);
		}
	}

	void ICFCViewModel.Connect(long sourcePinId, long destinationPinId)
	{
		if (Host.AttemptToModify())
		{
			ICFCItem obj = Host.ImplementationObject.Find(sourcePinId);
			ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
			ICFCItem obj3 = Host.ImplementationObject.Find(destinationPinId);
			ICFCPin val = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
			if (obj2 == null)
			{
				throw new NullReferenceException("SourcePin cannot be found!");
			}
			if (val == null)
			{
				throw new NullReferenceException("DestinationPin cannot be found!");
			}
			CFCConnectedEventArgs e = new CFCConnectedEventArgs((ICFCPin)(object)obj2, val);
			OnConnected(this, e);
		}
	}

	internal string GetPreselectedType(long nPosition)
	{
		GetOnlinePreselection(nPosition, out var stPreselectedType, out var _);
		return stPreselectedType;
	}

	private void GetOnlinePreselection(long nPosition, out string stPreselectedType, out string stInstancePath)
	{
		//IL_00e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0244: Unknown result type (might be due to invalid IL or missing references)
		//IL_0263: Unknown result type (might be due to invalid IL or missing references)
		//IL_021c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01f7: Unknown result type (might be due to invalid IL or missing references)
		stPreselectedType = (stInstancePath = string.Empty);
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ICFCImplementationObject implementationObject = Host.ImplementationObject;
		bool flag = typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)implementationObject).OwnerObject).GetType());
		try
		{
			PositionHelper.SplitPosition(nPosition, out nPositionId, out nPositionOffset);
			ICFCItem val = implementationObject.Find(nPositionId);
			ICFCElement val2 = null;
			if (val is ICFCElement)
			{
				val2 = (ICFCElement)(object)((val is ICFCElement) ? val : null);
			}
			else if (val is ICFCText)
			{
				object owner = ((val is ICFCText) ? val : null).OwningList.Owner;
				val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val2 == null)
			{
				return;
			}
			Guid guid = TypeGuidAttribute.FromObject((object)val2).Guid;
			ICFCText val3 = null;
			ICFCText val4 = null;
			if (!(guid == APEnvironment.CFCBoxElementTypeGuid) || val2.Inputs.Count + val2.Outputs.Count + 1 >= val2.Texts.Count || string.IsNullOrEmpty(Host.OnlineState.InstancePath))
			{
				return;
			}
			ICFCItem obj = val2.Texts[val2.Inputs.Count + val2.Outputs.Count + 1];
			val3 = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			ICFCItem obj2 = val2.Texts[val2.Inputs.Count + val2.Outputs.Count];
			val4 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			if (val4 != null)
			{
				stPreselectedType = val4.Text;
			}
			if (val3 == null)
			{
				return;
			}
			IPreCompileContext precompileContext = Common.GetPrecompileContext(Host.ProjectHandle, Host.ObjectGuid);
			if (precompileContext == null)
			{
				return;
			}
			IIdentifierInfo[] identifierInfo = precompileContext.GetIdentifierInfo(Host.ObjectGuid, val3.Text);
			if (identifierInfo == null || identifierInfo.Length == 0)
			{
				return;
			}
			if (((Enum)identifierInfo[0].Flags).HasFlag((Enum)(object)(IdentifierInfoFlag)128) && !flag)
			{
				int num = val3.Text.IndexOf('.');
				if (num < 0)
				{
					stInstancePath = $"{Host.OnlineState.InstancePath}.{val3.Text}";
				}
				else
				{
					stInstancePath = $"{Host.OnlineState.InstancePath}.{val3.Text.Substring(num + 1)}";
				}
			}
			else
			{
				int length = Host.OnlineState.InstancePath.LastIndexOf('.');
				stInstancePath = $"{Host.OnlineState.InstancePath.Substring(0, length)}.{val3.Text}";
			}
		}
		catch
		{
		}
	}

	internal string GetInstancePath(long nPosition)
	{
		GetOnlinePreselection(nPosition, out var _, out var stInstancePath);
		return stInstancePath;
	}
}
