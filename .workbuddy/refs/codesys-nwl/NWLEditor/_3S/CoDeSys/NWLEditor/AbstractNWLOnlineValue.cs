using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLOnlineValue : INWLOnlineValue
{
	protected uint? _value;

	private bool _valid;

	private NWLOnlineValueType _type;

	protected INWLOnlineValue _ovWiredOr;

	private FlowControlState _fcState;

	protected IVarRef _varRef;

	public virtual bool Valid
	{
		get
		{
			return _valid;
		}
		set
		{
			_valid = value;
		}
	}

	public virtual NWLOnlineValueType Type
	{
		get
		{
			return _type;
		}
		set
		{
			_type = value;
		}
	}

	public virtual INWLOnlineValue WiredOr
	{
		get
		{
			return _ovWiredOr;
		}
		set
		{
			_ovWiredOr = value;
		}
	}

	public virtual uint? Value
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

	public virtual FlowControlState FlowState
	{
		get
		{
			return _fcState;
		}
		set
		{
			_fcState = value;
		}
	}

	public virtual IVarRef VarRef => _varRef;
}
