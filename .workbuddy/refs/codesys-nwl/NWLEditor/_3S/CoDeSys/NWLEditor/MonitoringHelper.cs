#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class MonitoringHelper : IDisposable
{
	private LDictionary<IOnlineVarRef, GfxCell> _onlineVarRefToCell = new LDictionary<IOnlineVarRef, GfxCell>();

	private LDictionary<IOnlineVarRef, GfxCell> _onlineEnVarRefToCell = new LDictionary<IOnlineVarRef, GfxCell>();

	private LList<IOnlineVarRef> _pendingVars = new LList<IOnlineVarRef>();

	private LList<IOnlineVarRef> _pendingEnVars = new LList<IOnlineVarRef>();

	private OnlineVarRefEventHandler _ehOnlineVarRef;

	private OnlineVarRefEventHandler _ehOnlineEnVarRef;

	private bool _bDisposed;

	public MonitoringHelper(OnlineVarRefEventHandler ehOnlineVarRef, OnlineVarRefEventHandler ehOnlineENVarRef)
	{
		_ehOnlineVarRef = ehOnlineVarRef;
		_ehOnlineEnVarRef = ehOnlineENVarRef;
	}

	~MonitoringHelper()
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
		if (bDisposing && !_bDisposed)
		{
			UninstallAll();
		}
		_bDisposed = true;
	}

	internal void UninstallAll()
	{
		foreach (IOnlineVarRef key in _onlineVarRefToCell.Keys)
		{
			key.Changed -= _ehOnlineVarRef;
			key.Release();
		}
		_onlineVarRefToCell.Clear();
		foreach (IOnlineVarRef key2 in _onlineEnVarRefToCell.Keys)
		{
			key2.Changed -= _ehOnlineEnVarRef;
			key2.Release();
		}
		_onlineEnVarRefToCell.Clear();
	}

	internal GfxCell GetCell(IOnlineVarRef varRef)
	{
		GfxCell value = null;
		_onlineVarRefToCell.TryGetValue(varRef, out value);
		return value;
	}

	internal GfxCell GetENCell(IOnlineVarRef varRef)
	{
		return _onlineEnVarRefToCell[varRef];
	}

	internal void AddMonitorVariable(IOnlineVarRef onlineVarRef, GfxCell cell)
	{
		Debug.Assert(cell != null);
		_onlineVarRefToCell[onlineVarRef] = cell;
		_pendingVars.Add(onlineVarRef);
	}

	internal void AddMonitorEnVariable(IOnlineVarRef onlineEnVarRef, GfxCell cell)
	{
		Debug.Assert(cell != null);
		_onlineEnVarRefToCell[onlineEnVarRef] = cell;
		_pendingEnVars.Add(onlineEnVarRef);
	}

	internal void InvokePending()
	{
		foreach (IOnlineVarRef pendingVar in _pendingVars)
		{
			object[] args = new object[1] { pendingVar };
			pendingVar.SuspendMonitoring();
			pendingVar.Changed += _ehOnlineVarRef;
			((Delegate)(object)_ehOnlineVarRef).DynamicInvoke(args);
		}
		_pendingVars.Clear();
		foreach (IOnlineVarRef pendingEnVar in _pendingEnVars)
		{
			object[] args2 = new object[1] { pendingEnVar };
			pendingEnVar.SuspendMonitoring();
			pendingEnVar.Changed += _ehOnlineEnVarRef;
			((Delegate)(object)_ehOnlineEnVarRef).DynamicInvoke(args2);
		}
		_pendingEnVars.Clear();
	}

	public void SetMonitoringArea(int iStart, int iEnd)
	{
		if (_onlineVarRefToCell != null)
		{
			foreach (KeyValuePair<IOnlineVarRef, GfxCell> item in _onlineVarRefToCell)
			{
				if (item.Value.TopLevelParent is NWLNetworkCell nWLNetworkCell)
				{
					if (nWLNetworkCell.Number - 1 >= iStart && nWLNetworkCell.Number - 1 <= iEnd)
					{
						item.Key.ResumeMonitoring();
					}
					else
					{
						item.Key.SuspendMonitoring();
					}
				}
			}
		}
		if (_onlineEnVarRefToCell == null)
		{
			return;
		}
		foreach (KeyValuePair<IOnlineVarRef, GfxCell> item2 in _onlineEnVarRefToCell)
		{
			if (item2.Value.TopLevelParent is NWLNetworkCell nWLNetworkCell2)
			{
				if (nWLNetworkCell2.Number - 1 >= iStart && nWLNetworkCell2.Number - 1 <= iEnd)
				{
					item2.Key.ResumeMonitoring();
				}
				else
				{
					item2.Key.SuspendMonitoring();
				}
			}
		}
	}
}
