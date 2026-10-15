#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class InlineMonitoring : IDisposable
{
	private LDictionary<ICFCItem, WatchBox> _elementToWatchBox = new LDictionary<ICFCItem, WatchBox>();

	private LDictionary<IOnlineVarRef, WatchBox> _onlineVarRefToWatchBox = new LDictionary<IOnlineVarRef, WatchBox>();

	private LHashSet<ICFCItem> _visibleElements = new LHashSet<ICFCItem>();

	private LHashSet<ICFCItem> _newVisibleElements = new LHashSet<ICFCItem>();

	private OnlineVarRefEventHandler _handler;

	private OnlineState _onlineState;

	private GfxEdAdapter _adapter;

	private bool _bDuringRefill;

	private bool _bDisposed;

	private LList<ICFCMonitoringConnection> _monitoredConnections = new LList<ICFCMonitoringConnection>();

	private IHost _host;

	private bool _bFlowControlEnabled;

	public LList<ICFCMonitoringConnection> MonitoredConnections => _monitoredConnections;

	private DisplayMode DisplayMode => (DisplayMode)(OnlineOptionsHelper.DisplayMode switch
	{
		0 => 0, 
		2 => 2, 
		_ => 1, 
	});

	public event InlineMonitoringEventHandler Changed;

	public InlineMonitoring(GfxEdAdapter adapter, IHost host)
	{
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Expected O, but got Unknown
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		_adapter = adapter;
		_handler = new OnlineVarRefEventHandler(OnOnlineVarRefChanged);
		_host = host;
	}

	~InlineMonitoring()
	{
		Dispose(bDisposing: false);
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	private void Dispose(bool bDisposing)
	{
		if (!bDisposing || _bDisposed)
		{
			return;
		}
		foreach (WatchBox value in _elementToWatchBox.Values)
		{
			value.OnlineVarRef.Changed -= _handler;
			value.OnlineVarRef.Release();
			value.Release();
		}
		ReleaseMonitoringConnections();
		_bDisposed = true;
	}

	public bool CheckWatchboxOverlap(WatchBox watchBox)
	{
		bool result = false;
		foreach (WatchBox wb in GetWatchBoxes())
		{
			if (wb != watchBox && watchBox.Bounds.IntersectsWith(wb.Bounds) && watchBox.Bounds.X > 0 && wb.Bounds.X > 0)
			{
				result = true;
				ICFCItem key = _elementToWatchBox.FirstOrDefault((KeyValuePair<ICFCItem, WatchBox> p) => p.Value == watchBox).Key;
				if (key != null && !(key is ICFCElement))
				{
					_elementToWatchBox.Remove(key);
					break;
				}
				key = _elementToWatchBox.FirstOrDefault((KeyValuePair<ICFCItem, WatchBox> p) => p.Value == wb).Key;
				if (key != null && !(key is ICFCElement))
				{
					_elementToWatchBox.Remove(key);
					break;
				}
			}
		}
		return result;
	}

	internal string GetNeutralString(ICFCText text)
	{
		string result = string.Empty;
		if (text == null)
		{
			return result;
		}
		ICFCImplementationObject neutralImplementationObject = _adapter.Host.GetNeutralImplementationObject();
		if (neutralImplementationObject == null)
		{
			result = text.Text;
		}
		else
		{
			ICFCItem obj = neutralImplementationObject.Find(((ICFCItem)text).Id);
			ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			if (val != null)
			{
				result = val.Text;
			}
		}
		return result;
	}

	internal ICFCElement GetNeutralElement(long nId)
	{
		ICFCImplementationObject neutralImplementationObject = _adapter.Host.GetNeutralImplementationObject();
		if (neutralImplementationObject == null)
		{
			return null;
		}
		ICFCItem obj = neutralImplementationObject.Find(nId);
		return (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
	}

	public void Refill(IHost host, bool bRefillAlways)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e9: Invalid comparison between Unknown and I4
		//IL_0298: Unknown result type (might be due to invalid IL or missing references)
		//IL_02de: Unknown result type (might be due to invalid IL or missing references)
		//IL_02e4: Invalid comparison between Unknown and I4
		//IL_02e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ee: Invalid comparison between Unknown and I4
		//IL_020e: Unknown result type (might be due to invalid IL or missing references)
		//IL_012c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0131: Unknown result type (might be due to invalid IL or missing references)
		//IL_0398: Unknown result type (might be due to invalid IL or missing references)
		//IL_039f: Expected O, but got Unknown
		//IL_03d0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0440: Unknown result type (might be due to invalid IL or missing references)
		//IL_0447: Expected O, but got Unknown
		//IL_0478: Unknown result type (might be due to invalid IL or missing references)
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if ((!((object)(OnlineState)(ref _onlineState)).Equals((object)host.OnlineState) && !bRefillAlways) || !_adapter.Control.IsHandleCreated)
		{
			return;
		}
		try
		{
			_bDuringRefill = true;
			_onlineState = host.OnlineState;
			bool prepareValuesOnline = OptionsHelper.PrepareValuesOnline;
			IOnlineApplication application = APEnvironment.OnlineMgr.GetApplication(_onlineState.OnlineApplication);
			IOnlineApplication12 val = (IOnlineApplication12)(object)((application is IOnlineApplication12) ? application : null);
			_bFlowControlEnabled = val != null && val.FlowControlEnabled;
			foreach (WatchBox value in _elementToWatchBox.Values)
			{
				value.OnlineVarRef.Changed -= _handler;
				value.OnlineVarRef.Release();
				value.Release();
			}
			ReleaseMonitoringConnections();
			_elementToWatchBox.Clear();
			_onlineVarRefToWatchBox.Clear();
			_visibleElements.Clear();
			_newVisibleElements.Clear();
			if (_onlineState.InstancePath == null || host.ImplementationObject == null)
			{
				return;
			}
			DisplayMode displayMode = DisplayMode;
			CollectMonitoringItemsVisitor collectMonitoringItemsVisitor = new CollectMonitoringItemsVisitor();
			host.GetReducedImplementationObject(includePage: false).Accept((ICFCItemVisitor)(object)collectMonitoringItemsVisitor);
			IToken val5 = default(IToken);
			foreach (ICFCElement inputElement in collectMonitoringItemsVisitor.InputElements)
			{
				try
				{
					Debug.Assert(inputElement.Texts != null && inputElement.Texts.Count > 0);
					ICFCItem obj = inputElement.Texts[0];
					ICFCText val2 = (ICFCText)(object)((obj is ICFCText) ? obj : null);
					Debug.Assert(val2 != null);
					IScanner val3 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(val2.Text, false, false, false, false);
					Debug.Assert(val3 != null);
					IParser obj2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val3);
					Debug.Assert(obj2 != null);
					IExpression val4 = obj2.ParseOperand();
					bool flag = (int)val3.GetNext(ref val5) == 21;
					if (val4 != null && !val4.IsLiteral && flag)
					{
						CreateWatchBox((ICFCItem)(object)inputElement, GetNeutralString(val2), displayMode, bConnected: false, prepareValuesOnline);
					}
				}
				catch
				{
				}
			}
			foreach (ICFCElement outputElement in collectMonitoringItemsVisitor.OutputElements)
			{
				try
				{
					Debug.Assert(outputElement.Texts != null && outputElement.Texts.Count > 0);
					ICFCItem obj4 = outputElement.Texts[0];
					ICFCText val6 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
					Debug.Assert(val6 != null);
					CreateWatchBox((ICFCItem)(object)outputElement, GetNeutralString(val6), displayMode, bConnected: false, prepareValuesOnline);
				}
				catch
				{
				}
			}
			foreach (ICFCElement boxElement in collectMonitoringItemsVisitor.BoxElements)
			{
				bool flag2 = false;
				if ((int)boxElement.KindOfCall != 3 && (int)boxElement.KindOfCall != 2)
				{
					continue;
				}
				Debug.Assert(boxElement.Texts != null && boxElement.Texts.Count > 0);
				if (TypeGuidAttribute.FromObject((object)boxElement).Guid == APEnvironment.CFCBoxElementTypeGuid)
				{
					ICFCItem obj6 = boxElement.Texts[boxElement.Inputs.Count + boxElement.Outputs.Count + 1];
					ICFCText val7 = (ICFCText)(object)((obj6 is ICFCText) ? obj6 : null);
					Debug.Assert(val7 != null);
					for (int i = 0; i < boxElement.Inputs.Count; i++)
					{
						ICFCItem obj7 = boxElement.Texts[i];
						ICFCText val8 = (ICFCText)(object)((obj7 is ICFCText) ? obj7 : null);
						Debug.Assert(val8 != null);
						ICFCPin pin = (ICFCPin)boxElement.Inputs[i];
						flag2 = Common.IsConnected(host.GetReducedImplementationObject(includePage: false), pin);
						string stExpression = GetNeutralString(val7) + "." + GetNeutralString(val8);
						CreateWatchBox((ICFCItem)(object)val8, stExpression, displayMode, flag2, prepareValuesOnline);
					}
					for (int j = boxElement.Inputs.Count; j < boxElement.Inputs.Count + boxElement.Outputs.Count; j++)
					{
						ICFCItem obj8 = boxElement.Texts[j];
						ICFCText val9 = (ICFCText)(object)((obj8 is ICFCText) ? obj8 : null);
						Debug.Assert(val9 != null);
						ICFCPin pin2 = (ICFCPin)boxElement.Outputs[j - boxElement.Inputs.Count];
						flag2 = Common.IsConnected(host.GetReducedImplementationObject(includePage: false), pin2);
						string stExpression2 = GetNeutralString(val7) + "." + GetNeutralString(val9);
						CreateWatchBox((ICFCItem)(object)val9, stExpression2, displayMode, flag2, prepareValuesOnline);
					}
				}
			}
			FillMonitoringConnections();
		}
		finally
		{
			_bDuringRefill = false;
		}
	}

	private void ReleaseMonitoringConnections()
	{
		foreach (ICFCMonitoringConnection monitoredConnection in _monitoredConnections)
		{
			ICFCItem obj = _host.GetReducedImplementationObject(includePage: false).Find(monitoredConnection.ConnectionId);
			ICFCConnection connection = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
			Common.SetPinPen(_adapter, connection, Common.PEN_DEFAULT);
			if (monitoredConnection.OnlineVarRef != null)
			{
				try
				{
					monitoredConnection.OnlineVarRef.Changed -= _handler;
					monitoredConnection.OnlineVarRef.Release();
				}
				catch (Exception)
				{
				}
			}
		}
		_monitoredConnections.Clear();
	}

	private void FillMonitoringConnections()
	{
		ICFCImplementationObject reducedImplementationObject = _host.GetReducedImplementationObject(includePage: false);
		CollectMonitoringConnectionsVisitor collectMonitoringConnectionsVisitor = new CollectMonitoringConnectionsVisitor(this, reducedImplementationObject, _host);
		reducedImplementationObject.Accept((ICFCItemVisitor)(object)collectMonitoringConnectionsVisitor);
		if (((LList<ICFCMonitoringConnection>)collectMonitoringConnectionsVisitor.MonitoredConnections).Count <= 0)
		{
			return;
		}
		_monitoredConnections = (LList<ICFCMonitoringConnection>)collectMonitoringConnectionsVisitor.MonitoredConnections;
		foreach (ICFCMonitoringConnection monitoredConnection in _monitoredConnections)
		{
			if (monitoredConnection.OnlineVarRef != null)
			{
				monitoredConnection.OnlineVarRef.Changed -= _handler;
				monitoredConnection.OnlineVarRef.Changed += _handler;
			}
		}
	}

	internal void RepaintPins()
	{
		ICFCImplementationObject reducedImplementationObject = _host.GetReducedImplementationObject(includePage: false);
		foreach (ICFCMonitoringConnection monitoredConnection in _monitoredConnections)
		{
			ICFCItem obj = reducedImplementationObject.Find(monitoredConnection.ConnectionId);
			ICFCConnection connection = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
			Pen pen = Common.GetPenForConnection(monitoredConnection);
			if (pen == null)
			{
				pen = Pens.Black;
			}
			Common.SetPinPen(_adapter, connection, pen);
		}
	}

	internal WatchBox GetParameterWatchBox(ICFCItem item, string stExpression)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		if (!_elementToWatchBox.TryGetValue(item, out var value))
		{
			return CreateWatchBox(item, stExpression, DisplayMode, bConnected: false, bShowPreparedValue: true);
		}
		return value;
	}

	private WatchBox CreateWatchBox(ICFCItem item, string stExpression, DisplayMode displayMode, bool bConnected, bool bShowPreparedValue)
	{
		//IL_010a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0111: Invalid comparison between Unknown and I4
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0128: Unknown result type (might be due to invalid IL or missing references)
		//IL_012e: Invalid comparison between Unknown and I4
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005c: Expected O, but got Unknown
		//IL_0187: Unknown result type (might be due to invalid IL or missing references)
		//IL_0191: Unknown result type (might be due to invalid IL or missing references)
		IVarRef val = null;
		bool flag = false;
		try
		{
			if (_bFlowControlEnabled)
			{
				val = (IVarRef)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetFlowVarReference(stExpression, _onlineState.InstancePath, item.Id);
				if (val == null && item is ICFCElement)
				{
					foreach (ICFCText item2 in (IEnumerable)((ICFCElement)item).Texts)
					{
						ICFCText val2 = item2;
						val = (IVarRef)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetFlowVarReference(stExpression, _onlineState.InstancePath, ((ICFCItem)val2).Id);
						if (val != null)
						{
							break;
						}
					}
				}
			}
			else
			{
				val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(stExpression, _onlineState.InstancePath);
			}
			if (val != null && val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		if (val == null)
		{
			try
			{
				val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(_onlineState.OnlineApplication, stExpression);
				if (val.GetFlag((VarRefFlag)4))
				{
					val = null;
				}
			}
			catch
			{
			}
		}
		if (val == null)
		{
			return null;
		}
		if (val.GetFlag((VarRefFlag)2) && (int)((IType)val.WatchExpression.Type).Class != 22)
		{
			return null;
		}
		if (item is ICFCText && (int)((IType)val.WatchExpression.Type).Class == 0 && bConnected && !_adapter.ForcedValueCache.Values.Contains(item.Id))
		{
			return null;
		}
		if (_bFlowControlEnabled && val.GetFlag((VarRefFlag)256))
		{
			flag = true;
		}
		IOnlineVarRef val3 = null;
		try
		{
			val3 = APEnvironment.OnlineMgr.CreateWatch(val);
		}
		catch (Exception)
		{
			return null;
		}
		WatchBox watchBox = new WatchBox(item, val, val3, displayMode, bShowPreparedValue, _bFlowControlEnabled, _onlineState);
		if (flag)
		{
			watchBox.ReachedOnly = flag;
		}
		_elementToWatchBox[item] = watchBox;
		_onlineVarRefToWatchBox[val3] = watchBox;
		val3.SuspendMonitoring();
		val3.Changed += _handler;
		return watchBox;
	}

	public void SetMonitoringArea(Rectangle rect)
	{
		//IL_00fc: Unknown result type (might be due to invalid IL or missing references)
		//IL_013d: Unknown result type (might be due to invalid IL or missing references)
		_newVisibleElements.Clear();
		foreach (ICFCItem key in _elementToWatchBox.Keys)
		{
			if (key is ICFCElement && key.Bounds.IntersectsWith(rect))
			{
				_newVisibleElements.Add(key);
			}
			else if (key is ICFCElement)
			{
				GfxCell cellForItem = _adapter.GetCellForItem(key.Id);
				if (cellForItem != null && _adapter.PixelToGrid(cellForItem.Bounds).IntersectsWith(rect))
				{
					_newVisibleElements.Add(key);
				}
			}
			else
			{
				if (!(key is ICFCText) || key.OwningList.Owner == null || !(key.OwningList.Owner is ICFCElement))
				{
					continue;
				}
				GfxCell cellForItem2 = _adapter.GetCellForItem(key.Id);
				if (cellForItem2 != null)
				{
					Rectangle rectangle = new Rectangle(((ICFCItem)(ICFCElement)key.OwningList.Owner).Bounds.X + _adapter.PixelToGrid(cellForItem2.Bounds.Location).X, ((ICFCItem)(ICFCElement)key.OwningList.Owner).Bounds.Y + _adapter.PixelToGrid(cellForItem2.Bounds.Location).Y, key.Bounds.Width, key.Bounds.Height);
					if (rectangle.IntersectsWith(rect))
					{
						_newVisibleElements.Add(key);
					}
				}
			}
		}
		foreach (ICFCItem visibleElement in _visibleElements)
		{
			if (!_newVisibleElements.Contains(visibleElement))
			{
				_elementToWatchBox.TryGetValue(visibleElement, out var value);
				if (value != null)
				{
					value.OnlineVarRef.SuspendMonitoring();
				}
			}
		}
		foreach (ICFCItem newVisibleElement in _newVisibleElements)
		{
			if (!_visibleElements.Contains(newVisibleElement))
			{
				_elementToWatchBox.TryGetValue(newVisibleElement, out var value2);
				if (value2 != null)
				{
					value2.OnlineVarRef.ResumeMonitoring();
				}
			}
		}
		_visibleElements.Clear();
		foreach (ICFCItem newVisibleElement2 in _newVisibleElements)
		{
			_visibleElements.Add(newVisibleElement2);
		}
	}

	public WatchBox GetWatchBox(ICFCItem item)
	{
		_elementToWatchBox.TryGetValue(item, out var value);
		return value;
	}

	public IEnumerable<WatchBox> GetWatchBoxes()
	{
		LList<WatchBox> lList = new LList<WatchBox>();
		foreach (ICFCItem visibleElement in _visibleElements)
		{
			_elementToWatchBox.TryGetValue(visibleElement, out var value);
			if (value != null)
			{
				lList.Add(value);
			}
		}
		return lList;
	}

	internal IOnlineVarRef GetOnlineVarRef(ICFCItem item)
	{
		if (_elementToWatchBox.TryGetValue(item, out var value))
		{
			return value.OnlineVarRef;
		}
		return null;
	}

	internal IVarRef GetVarRef(string stExpression)
	{
		IVarRef val = null;
		try
		{
			val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(stExpression, _onlineState.InstancePath);
			if (val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		if (val == null)
		{
			try
			{
				val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(_onlineState.OnlineApplication, stExpression);
				if (val.GetFlag((VarRefFlag)4))
				{
					val = null;
				}
			}
			catch
			{
			}
		}
		return val;
	}

	internal WatchBox GetWatchBoxAt(Point pointCanvas)
	{
		foreach (ICFCItem visibleElement in _visibleElements)
		{
			_elementToWatchBox.TryGetValue(visibleElement, out var value);
			if (value != null && IsPointInsideWatchBox(value, pointCanvas))
			{
				return value;
			}
		}
		return null;
	}

	private bool IsPointInsideWatchBox(WatchBox box, Point pointPosition)
	{
		if (box.Location.X > 0 && box.Location.Y > 0)
		{
			int num = box.Location.X + box.Size.Width;
			int num2 = box.Location.Y + box.Size.Height;
			if (pointPosition.X > box.Location.X && pointPosition.X < num && pointPosition.Y > box.Location.Y && pointPosition.Y < num2)
			{
				return true;
			}
		}
		return false;
	}

	protected virtual void OnChanged(InlineMonitoringEventArgs e)
	{
		if (this.Changed != null)
		{
			this.Changed(this, e);
		}
	}

	private void OnOnlineVarRefChanged(IOnlineVarRef onlineVarRef)
	{
		if (!_bDuringRefill)
		{
			RepaintPins();
			_onlineVarRefToWatchBox.TryGetValue(onlineVarRef, out var value);
			if (value != null)
			{
				OnChanged(new InlineMonitoringEventArgs(value));
			}
			else
			{
				OnChanged(new InlineMonitoringEventArgs(new WatchBox(_bFlowControlEnabled)));
			}
		}
	}
}
