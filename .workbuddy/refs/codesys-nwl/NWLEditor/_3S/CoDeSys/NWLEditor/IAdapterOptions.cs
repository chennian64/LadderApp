using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterOptions
{
	string Font { get; set; }

	float FontSize { get; set; }

	bool LineHighlight { get; set; }

	Color LineHighlightColor { get; set; }

	Color MarginBackgroundColor { get; set; }

	Color MarginForegroundColor { get; set; }

	Color MarginHighlightColor { get; set; }

	Color MarginFocusBorderColor { get; set; }

	Color MarginNoFocusBorderColor { get; set; }

	string MarginFont { get; set; }

	float MarginFontSize { get; set; }

	FontStyle MarginFontStyle { get; set; }

	bool MarginLineNumbers { get; set; }

	bool MarginHighlightCurrentLine { get; set; }

	ClickAction MarginClickAction { get; set; }

	ClickAction MarginShiftClickAction { get; set; }

	ClickAction MarginControlClickAction { get; set; }

	ClickAction MarginAltClickAction { get; set; }

	Color CommentForegroundColor { get; set; }

	Color CommentBackgroundColor { get; set; }

	bool CommentHasBackgroundColor { get; }

	FontStyle CommentFontStyle { get; set; }

	Color ErrorForegroundColor { get; set; }

	Color ErrorBackgroundColor { get; set; }

	FontStyle ErrorFontStyle { get; set; }

	bool EnableInlineMonitoring { get; set; }

	Color MonitoringForegroundColor { get; set; }

	Color MonitoringBackgroundColor { get; set; }

	int MonitoringFloatPrecision { get; set; }

	int MonitoringStringLength { get; set; }

	Color FlowControlForegroundColor { get; set; }

	Color FlowControlBackgroundColor { get; set; }

	Color BooleanForegroundColor { get; set; }

	Color BooleanBackgroundColor { get; set; }

	FontStyle BooleanFontStyle { get; set; }

	bool DisplayStraightConnections { get; set; }

	bool NetworkLinebreaksLD { get; set; }

	bool NetworkLinebreaksFBD { get; set; }

	bool ShowNetworkTitle { get; set; }

	bool ShowNetworkComment { get; set; }

	bool ShowOperandComment { get; set; }

	bool ShowSymbolAddress { get; set; }

	bool ShowSymbolComment { get; set; }

	bool FixedSizeOperand { get; set; }

	int OperandWidth { get; set; }

	int OperandHeight { get; set; }

	int OperandCommentHeight { get; set; }

	int SymbolCommentHeight { get; set; }

	bool ShowBoxIcon { get; set; }

	bool EmptyFBPins { get; set; }

	bool PlaceholderOperand { get; set; }

	int DefaultFBDNetworkContent { get; set; }

	int DefaultLDNetworkContent { get; set; }

	int DefaultILNetworkContent { get; set; }

	int AfterInsertionSelectFBD { get; set; }

	int AfterInsertionSelectLD { get; set; }

	int AfterInsertionSelectIL { get; set; }

	int PrintFitMethod { get; set; }

	bool PrintAvoidElementsCut { get; set; }

	bool PrintMarkConnections { get; set; }

	bool ShowNetworkSeparators { get; set; }

	bool EnableIL { get; set; }
}
