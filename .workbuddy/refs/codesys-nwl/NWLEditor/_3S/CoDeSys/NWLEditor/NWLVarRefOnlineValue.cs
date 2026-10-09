using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLVarRefOnlineValue : AbstractNWLOnlineValue
{
	private IOnlineVarRef _onlineVarRef;

	public override uint? Value
	{
		get
		{
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			if (_onlineVarRef != null && (int)_onlineVarRef.State == 0)
			{
				object value = _onlineVarRef.Value;
				if (value is bool)
				{
					return ((bool)value) ? 1u : 0u;
				}
				if (value is int)
				{
					return (uint)(int)value;
				}
				if (value is long)
				{
					return (uint)(long)value;
				}
				if (value is short)
				{
					return (uint)(short)value;
				}
				if (value is sbyte)
				{
					return (uint)(sbyte)value;
				}
				if (value is uint)
				{
					return (uint)value;
				}
				if (value is ushort)
				{
					return (ushort)value;
				}
				if (value is byte)
				{
					return (byte)value;
				}
				return null;
			}
			return null;
		}
	}

	public override bool Valid
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0014: Invalid comparison between Unknown and I4
			try
			{
				return _onlineVarRef != null && (int)_onlineVarRef.State == 0;
			}
			catch
			{
			}
			return false;
		}
	}

	public IOnlineVarRef OnlineVarRef => _onlineVarRef;

	public override NWLOnlineValueType Type
	{
		get
		{
			//IL_0018: Unknown result type (might be due to invalid IL or missing references)
			//IL_001d: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Unknown result type (might be due to invalid IL or missing references)
			//IL_005c: Expected I4, but got Unknown
			if (_onlineVarRef != null)
			{
				TypeClass @class = ((IType)_onlineVarRef.Expression.Type).Class;
				switch ((int)@class)
				{
				case 0:
					return NWLOnlineValueType.typeBool;
				case 6:
				case 7:
				case 8:
					return NWLOnlineValueType.typeSigned;
				case 2:
				case 3:
				case 4:
				case 5:
				case 9:
				case 10:
				case 11:
				case 12:
				case 13:
					return NWLOnlineValueType.typeUnsigned;
				default:
					return NWLOnlineValueType.typeUnknown;
				}
			}
			return NWLOnlineValueType.typeUnknown;
		}
		set
		{
		}
	}

	public NWLVarRefOnlineValue(IVarRef varRef, IOnlineVarRef onlineVarRef)
	{
		_varRef = varRef;
		_onlineVarRef = onlineVarRef;
	}
}
