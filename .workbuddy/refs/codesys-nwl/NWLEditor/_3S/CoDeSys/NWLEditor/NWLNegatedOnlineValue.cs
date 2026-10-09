namespace _3S.CoDeSys.NWLEditor;

internal class NWLNegatedOnlineValue : AbstractNWLOnlineValue
{
	private INWLOnlineValue _originalValue;

	public INWLOnlineValue OriginalValue => _originalValue;

	public override uint? Value
	{
		get
		{
			if (_originalValue.Value.HasValue)
			{
				return (_originalValue.Value.Value != 1) ? 1u : 0u;
			}
			return null;
		}
	}

	public override bool Valid => _originalValue.Valid;

	public override NWLOnlineValueType Type => NWLOnlineValueType.typeBool;

	public override INWLOnlineValue WiredOr => null;

	public NWLNegatedOnlineValue(INWLOnlineValue originalValue)
	{
		_originalValue = originalValue;
	}
}
