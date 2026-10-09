namespace _3S.CoDeSys.NWLEditor;

internal abstract class NWLElementPosition
{
	public const long Text = 0L;

	public const long BoxInConnector = 17592186044416L;

	public const long BoxOutConnector = 35184372088832L;

	public const long OperandInConnector = 52776558133248L;

	public const long OperandOutConnector = 70368744177664L;

	public const long MainConnector = 87960930222080L;

	public const long MuxInConnector = 105553116266496L;

	public const long MuxOutConnector = 123145302310912L;

	public const long BarLeft = 140737488355328L;

	public const long BarRight = 158329674399744L;

	public const long Box = 105553116266496L;

	public const long Comment = 123145302310912L;

	public const long SymbolComment = 140737488355328L;

	public const long Address = 158329674399744L;

	public const long Monitoring = 175921860444160L;

	public const long SubNetwork = 193514046488576L;

	public const long Void = 211106232532992L;

	public const long OperandOut = 246290604621824L;

	public const long Network = 0L;

	public const long NetworkTitle = 17592186044416L;

	public const long NetworkLabel = 35184372088832L;

	public const long DemuxLine = 17592186044416L;

	public static long Combine(long idItem, long positionType)
	{
		return idItem | positionType;
	}

	public static void Split(long idCombined, out long idElement, out long positionType)
	{
		idElement = idCombined & 0xFFFFFFFFFFFL;
		positionType = idCombined & 0xF00000000000L;
	}

	public static long GetItemId(long idCombined)
	{
		return idCombined & 0xFFFFFFFFFFFL;
	}

	public static long GetPositionType(long idCombined)
	{
		return idCombined & 0xF00000000000L;
	}
}
