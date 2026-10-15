#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CollectMonitoringConnectionsVisitor : AbstractCFCItemVisitor
{
	private InlineMonitoring _monitoring;

	private ICFCImplementationObject _implObj;

	private LList<ICFCMonitoringConnection> _monitoredConnections = new LList<ICFCMonitoringConnection>();

	private IHost _host;

	public IEnumerable<ICFCMonitoringConnection> MonitoredConnections => _monitoredConnections;

	public CollectMonitoringConnectionsVisitor(InlineMonitoring monitoring, ICFCImplementationObject implObj, IHost host)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		if (monitoring == null)
		{
			throw new ArgumentNullException("monitoring");
		}
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		_monitoring = monitoring;
		_implObj = implObj;
		_host = host;
	}

	private IVarRef GetVarRef(string stExpression, long lPosition)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		if (stExpression == null)
		{
			return null;
		}
		IVarRef val = null;
		_ = _host.OnlineState.InstancePath + "." + stExpression;
		try
		{
			IOnlineApplication application = APEnvironment.OnlineMgr.GetApplication(_host.OnlineState.OnlineApplication);
			IOnlineApplication12 val2 = (IOnlineApplication12)(object)((application is IOnlineApplication12) ? application : null);
			val = (IVarRef)((val2 == null || !val2.FlowControlEnabled) ? ((object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(stExpression, _host.OnlineState.InstancePath)) : ((object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetFlowVarReference(stExpression, _host.OnlineState.InstancePath, lPosition)));
			if (val != null && val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		if (val != null)
		{
			return val;
		}
		try
		{
			val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(_host.OnlineState.OnlineApplication, stExpression);
			if (val != null && val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		return val;
	}

	protected override void DoAction(ICFCConnection item)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00aa: Expected O, but got Unknown
		//IL_0290: Unknown result type (might be due to invalid IL or missing references)
		//IL_0295: Unknown result type (might be due to invalid IL or missing references)
		//IL_0297: Unknown result type (might be due to invalid IL or missing references)
		//IL_029a: Invalid comparison between Unknown and I4
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ee: Unknown result type (might be due to invalid IL or missing references)
		//IL_037b: Unknown result type (might be due to invalid IL or missing references)
		APEnvironment.OnlineMgr.GetApplication(_host.OnlineState.OnlineApplication);
		if (string.IsNullOrEmpty(_host.OnlineState.InstancePath))
		{
			return;
		}
		ICFCItem obj = _implObj.Find(item.SourcePinId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		ICFCItem obj2 = _implObj.Find(item.DestinationPinId);
		ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
		if (val == null || ((ICFCItem)val).OwningList == null || ((ICFCItem)val).OwningList.Owner == null || !(((ICFCItem)val).OwningList.Owner is ICFCElement))
		{
			return;
		}
		ICFCElement val3 = (ICFCElement)((ICFCItem)val).OwningList.Owner;
		Guid guid = TypeGuidAttribute.FromObject((object)val3).Guid;
		if (guid == APEnvironment.CFCInputElementTypeGuid || guid == APEnvironment.CFCOutputElementTypeGuid)
		{
			try
			{
				ICFCElement neutralElement = _monitoring.GetNeutralElement(((ICFCItem)val3).Id);
				string stExpression = ((neutralElement != null) ? ((ICFCItem)neutralElement).GetExpression(0) : ((ICFCItem)val3).GetExpression(0));
				IVarRef varRef = GetVarRef(stExpression, ((ICFCItem)val3).Id);
				IOnlineVarRef val4 = null;
				if (varRef != null && varRef.AddressInfo != null && varRef.AddressInfo.Size <= 32767 && ((!(varRef is IFlowVarRef) && (int)((IType)varRef.WatchExpression.Type).Class == 0) || varRef is IFlowVarRef))
				{
					val4 = CreateWatchAndAdd(item, varRef);
				}
				if (val4 == null)
				{
					Debug.Assert(val3.Texts != null && val3.Texts.Count > 0);
					ICFCItem obj3 = val3.Texts[0];
					ICFCText val5 = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
					Debug.Assert(val5 != null);
					varRef = GetVarRef(val5.Text, ((ICFCItem)val5).Id);
					if (varRef != null && varRef.AddressInfo != null && varRef.AddressInfo.Size <= 32767 && ((!(varRef is IFlowVarRef) && (int)((IType)varRef.WatchExpression.Type).Class == 0) || varRef is IFlowVarRef))
					{
						val4 = CreateWatchAndAdd(item, varRef);
					}
					if (val4 == null)
					{
						IScanner val6 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(val5.Text, false, false, false, false);
						Debug.Assert(val6 != null);
						IParser obj4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val6);
						Debug.Assert(obj4 != null);
						if (bool.TryParse(((IExprement)obj4.ParseOperand()).ToString(), out var result))
						{
							if (val.Negated)
							{
								result = !result;
							}
							_monitoredConnections.Add(CreateMonitoringConnection(((ICFCItem)item).Id, (TypeClass)0, result));
						}
					}
				}
				return;
			}
			catch (Exception)
			{
				return;
			}
		}
		PinDirection direction = val.Direction;
		if ((int)direction != 1)
		{
			return;
		}
		int num = val3.Outputs.IndexOf((ICFCItem)(object)val);
		try
		{
			ICFCElement neutralElement2 = _monitoring.GetNeutralElement(((ICFCItem)val3).Id);
			string stExpression2 = ((neutralElement2 != null) ? ((ICFCItem)neutralElement2).GetExpression(num) : ((ICFCItem)val3).GetExpression(num));
			IVarRef varRef2 = GetVarRef(stExpression2, ((ICFCItem)val3).Id);
			if (varRef2 == null && guid == APEnvironment.CFCBoxElementTypeGuid)
			{
				ICFCItem obj5 = val3.Texts[num + val3.Inputs.Count];
				ICFCText val7 = (ICFCText)(object)((obj5 is ICFCText) ? obj5 : null);
				if (val7 != null)
				{
					varRef2 = GetVarRef(stExpression2, ((ICFCItem)val7).Id);
				}
			}
			if (varRef2 == null && val2 != null)
			{
				varRef2 = GetVarRef(stExpression2, ((ICFCItem)val2).Id);
			}
			if (varRef2 != null && varRef2.AddressInfo != null && varRef2.AddressInfo.Size <= 32767 && ((!(varRef2 is IFlowVarRef) && (int)((IType)varRef2.WatchExpression.Type).Class == 0) || varRef2 is IFlowVarRef))
			{
				CreateWatchAndAdd(item, varRef2);
			}
		}
		catch (Exception)
		{
		}
	}

	private IOnlineVarRef CreateWatchAndAdd(ICFCConnection item, IVarRef varRef)
	{
		IOnlineVarRef val = APEnvironment.OnlineMgr.CreateWatch(varRef);
		if (val != null)
		{
			_monitoredConnections.Add(CreateMonitoringConnection(((ICFCItem)item).Id, val));
		}
		return val;
	}

	private ICFCMonitoringConnection CreateMonitoringConnection(long connectionId, TypeClass typeclass, object value)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		ICFCMonitoringConnection obj = APEnvironment.CreateCFCMonitoringConnection();
		obj.ConnectionId = connectionId;
		obj.TypeClass = typeclass;
		obj.Value = value;
		return obj;
	}

	private ICFCMonitoringConnection CreateMonitoringConnection(long connectionId, IOnlineVarRef onlineVarRef)
	{
		if (onlineVarRef == null)
		{
			throw new ArgumentNullException("onlineVarRef");
		}
		ICFCMonitoringConnection obj = APEnvironment.CreateCFCMonitoringConnection();
		obj.ConnectionId = connectionId;
		obj.OnlineVarRef = onlineVarRef;
		return obj;
	}

	protected override void DoActionFinal(ICFCImplementationObject item)
	{
	}
}
