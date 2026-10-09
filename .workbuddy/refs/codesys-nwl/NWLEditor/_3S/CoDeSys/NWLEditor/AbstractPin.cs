namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractPin
{
	protected string _stName = string.Empty;

	protected string _stType = string.Empty;

	protected string _stHint = string.Empty;

	protected bool _bInput;

	protected int _nIndex;

	private PinAttribute _pinAttribute;

	private AbstractNWLTextCell _nameCell;

	private NWLBoxConnectorCell _connectorCell;

	public bool Input => _bInput;

	public string Name => _stName;

	public string Type
	{
		get
		{
			return _stType;
		}
		set
		{
			_stType = value;
		}
	}

	public string Hint => _stHint;

	public PinAttribute PinAttribute
	{
		get
		{
			return _pinAttribute;
		}
		set
		{
			_pinAttribute = value;
		}
	}

	public AbstractNWLTextCell NameCell
	{
		get
		{
			return _nameCell;
		}
		set
		{
			_nameCell = value;
		}
	}

	public NWLBoxConnectorCell ConnectorCell
	{
		get
		{
			return _connectorCell;
		}
		set
		{
			_connectorCell = value;
		}
	}

	public int Index => _nIndex;
}
