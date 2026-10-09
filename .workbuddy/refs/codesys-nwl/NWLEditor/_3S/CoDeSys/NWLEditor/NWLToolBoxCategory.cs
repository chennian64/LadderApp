using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

public class NWLToolBoxCategory : IToolBoxCategory
{
	public static readonly NWLToolBoxCategory General = new NWLToolBoxCategory(Strings.NWLGeneralCategory_Description, Strings.NWLGeneralCategory_Name);

	public static readonly NWLToolBoxCategory BooleanOperators = new NWLToolBoxCategory(Strings.NWLBooleanOperatorsCategory_Description, Strings.NWLBooleanOperatorsCategory_Name);

	public static readonly NWLToolBoxCategory LadderElements = new NWLToolBoxCategory(Strings.NWLLadderElementsCategory_Description, Strings.NWLLadderElementsCategory_Name);

	public static readonly NWLToolBoxCategory MathOperators = new NWLToolBoxCategory(Strings.NWLMathOperatorsCategory_Description, Strings.NWLMathOperatorsCategory_Name);

	public static readonly NWLToolBoxCategory OtherOperators = new NWLToolBoxCategory(Strings.NWLOtherOperatorsCategory_Description, Strings.NWLOtherOperatorsCategory_Name);

	public static readonly NWLToolBoxCategory FunctionBlocks = new NWLToolBoxCategory(AdStrings.FunctionBlocksCategoryDescription, AdStrings.FunctionBlocksCategoryName);

	public static readonly NWLToolBoxCategory POUs = new NWLToolBoxCategory(Strings.NWLPOUsCategory_Description, Strings.NWLPOUsCategory_Name);

	public static readonly NWLToolBoxCategory StandardFBs = new NWLToolBoxCategory(Strings.NWLStandardFBsCategory_Description, Strings.NWLStandardFBsCategory_Name);

	private string _stDescription;

	private string _stText;

	public string Description => _stDescription;

	public string Text => _stText;

	private NWLToolBoxCategory(string stDescription, string stText)
	{
		_stDescription = stDescription;
		_stText = stText;
	}
}
