using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{1E4091D3-6357-4FBA-8FCC-88A04E43B957}")]
public class CFCMonitoringConnection : ICFCMonitoringConnection
{
	private long _connectionId;

	private TypeClass _typeClass;

	private object _value;

	private IOnlineVarRef _onlineVarRef;

	public long ConnectionId
	{
		get
		{
			return _connectionId;
		}
		set
		{
			_connectionId = value;
		}
	}

	public TypeClass TypeClass
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _typeClass;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_typeClass = value;
		}
	}

	public object Value
	{
		get
		{
			return _value;
		}
		set
		{
			_value = value;
		}
	}

	public IOnlineVarRef OnlineVarRef
	{
		get
		{
			return _onlineVarRef;
		}
		set
		{
			_onlineVarRef = value;
		}
	}
}
