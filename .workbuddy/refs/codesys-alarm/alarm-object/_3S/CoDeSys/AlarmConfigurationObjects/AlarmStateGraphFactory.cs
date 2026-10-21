using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{C36504B4-199A-4042-B83A-0B400253C98A}")]
internal sealed class AlarmStateGraphFactory : IAlarmStateGraphFactory
{
	public IAlarmStateGraph CreateInstance(AcknowledgeMethod acknowledgeMethod)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Expected I4, but got Unknown
		IAlarmStateGraph result = null;
		switch (acknowledgeMethod - 1)
		{
		case 0:
			result = (IAlarmStateGraph)(object)new StateGraphAck();
			break;
		case 1:
			result = (IAlarmStateGraph)(object)new StateGraphRep();
			break;
		case 2:
			result = (IAlarmStateGraph)(object)new StateGraphRepAck();
			break;
		case 5:
			result = (IAlarmStateGraph)(object)new StateGraphAckRep();
			break;
		case 6:
			result = (IAlarmStateGraph)(object)new StateGraphAckRepAck();
			break;
		}
		return result;
	}
}
