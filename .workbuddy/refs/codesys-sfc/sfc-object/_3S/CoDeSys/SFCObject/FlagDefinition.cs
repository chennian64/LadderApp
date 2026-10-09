namespace _3S.CoDeSys.SFCObject;

public abstract class FlagDefinition
{
	protected Flags _flag;

	public static readonly string[] FLAGS_VARIABLE = new string[15]
	{
		"SFCEnableLimit", "SFCInit", "SFCReset", "SFCQuitError", "SFCPause", "SFCError", "SFCTrans", "SFCErrorStep", "SFCErrorPOU", "SFCCurrentStep",
		"SFCTip", "SFCTipMode", "MAX", "SFCErrorAnalyzation", "SFCErrorAnalyzationTable"
	};

	public static readonly string[] FLAGS_VARIABLE_TYPE = new string[15]
	{
		"BOOL", "BOOL", "BOOL", "BOOL", "BOOL", "BOOL", "BOOL", "STRING", "STRING", "STRING",
		"BOOL", "BOOL", "FFFFFF", "STRING", "ARRAY [0..TABLE_UPPER_BOUND] OF ExpressionResult"
	};

	protected static readonly string[] FLAGS_DESCRIPTION_ID = new string[15]
	{
		"Flag.Description.EnableLimit", "Flag.Description.Init", "Flag.Description.Reset", "Flag.Description.QuitError", "Flag.Description.Pause", "Flag.Description.Error", "Flag.Description.Trans", "Flag.Description.ErrorStep", "Flag.Description.ErrorPOU", "Flag.Description.CurrentStep",
		"Flag.Description.Tip", "Flag.Description.TipMode", "Flag.Description.MaxFlags", "Flag.Description.SFCErrorAnalyzation", "Flag.Description.SFCErrorAnalyzationTable"
	};

	public abstract bool Use { get; set; }

	public abstract bool Declare { get; set; }

	public string Variable => FLAGS_VARIABLE[_flag];

	public string Description => Strings.GetString(FLAGS_DESCRIPTION_ID[_flag]);

	public FlagDefinition(Flags flag)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		_flag = flag;
	}
}
