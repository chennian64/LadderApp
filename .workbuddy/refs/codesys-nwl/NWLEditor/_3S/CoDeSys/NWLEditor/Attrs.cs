using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class Attrs
{
	private static Font s_fontAddress;

	private static Font s_fontBoxType;

	internal static GfxCellAttributes Network { get; set; }

	internal static GfxCellAttributes Comment { get; set; }

	internal static GfxCellAttributes ILComment { get; set; }

	internal static GfxCellAttributes Title { get; set; }

	internal static GfxCellAttributes Label { get; set; }

	internal static GfxCellAttributes Operand { get; set; }

	internal static GfxCellAttributes Operator { get; set; }

	internal static GfxCellAttributes ILOperand { get; set; }

	internal static GfxCellAttributes OnlineILOperand { get; set; }

	internal static GfxCellAttributes OnlineILOperator { get; set; }

	internal static GfxCellAttributes Error { get; set; }

	internal static GfxCellAttributes CriticalError { get; set; }

	internal static GfxCellAttributes MonitoringBox { get; set; }

	internal static GfxCellAttributes FlowControlBox { get; set; }

	internal static GfxCellAttributes Connector { get; set; }

	internal static GfxCellAttributes OperandContainer { get; set; }

	internal static GfxCellAttributes SymbolComment { get; set; }

	internal static GfxCellAttributes Address { get; set; }

	internal static GfxCellAttributes SafeOperand { get; set; }

	internal static GfxCellAttributes SafeConnector { get; set; }

	internal static GfxCellAttributes SafeOperandIncorrect { get; set; }

	internal static GfxCellAttributes Box { get; set; }

	internal static GfxCellAttributes BoxType { get; set; }

	internal static GfxCellAttributes IllegalOperand { get; set; }

	internal static GfxCellAttributes SafeBox { get; set; }

	internal static GfxCellAttributes True { get; set; }

	internal static GfxCellAttributes False { get; set; }

	internal static GfxCellAttributes White { get; set; }

	internal static GfxCellAttributes Active { get; set; }

	internal static GfxCellAttributes Inactive { get; set; }

	internal static GfxCellAttributes Gray { get; set; }

	internal static GfxCellAttributes TrueReached { get; set; }

	internal static GfxCellAttributes FalseReached { get; set; }

	internal static GfxCellAttributes BooleanLiteral { get; set; }

	internal static GfxCellAttributes SafeBooleanLiteral { get; set; }

	internal static GfxCellAttributes PinGroupName { get; set; }

	internal static GfxCellAttributes STSnippet { get; set; }

	internal static Font FontNetwork { get; set; }

	internal static Font FontOperator { get; set; }

	internal static Font FontMonitoring { get; set; }

	internal static Font FontBooleanLiteral { get; set; }

	static Attrs()
	{
		Title = new GfxCellAttributes();
		Title.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Title.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		Label = new GfxCellAttributes();
		Label.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Label.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		Operand = new GfxCellAttributes();
		Operand.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Operand.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		ILOperand = new GfxCellAttributes();
		ILOperand.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		ILOperand.Define(StandardCellAttributes.BACK_COLOR, Color.WhiteSmoke);
		Operator = new GfxCellAttributes();
		Operator.Define(StandardCellAttributes.FORE_COLOR, Color.Blue);
		Operator.Define(StandardCellAttributes.BACK_COLOR, Color.WhiteSmoke);
		OnlineILOperand = new GfxCellAttributes();
		OnlineILOperand.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		OnlineILOperand.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		OnlineILOperator = new GfxCellAttributes();
		OnlineILOperator.Define(StandardCellAttributes.FORE_COLOR, Color.Blue);
		OnlineILOperator.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		Error = new GfxCellAttributes();
		Error.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Error.Define(StandardCellAttributes.BACK_COLOR, Color.LightPink);
		CriticalError = new GfxCellAttributes();
		CriticalError.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		CriticalError.Define(StandardCellAttributes.BACK_COLOR, Color.Red);
		BoxType = new GfxCellAttributes();
		BoxType.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		BoxType.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		PinGroupName = new GfxCellAttributes();
		PinGroupName.Define(StandardCellAttributes.FORE_COLOR, Color.Blue);
		PinGroupName.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		SafeOperand = new GfxCellAttributes();
		SafeOperand.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		SafeOperand.Define(StandardCellAttributes.BACK_COLOR, CommonDefinitions.SafetyStandardYellow);
		SafeOperandIncorrect = new GfxCellAttributes();
		SafeOperandIncorrect.Define(StandardCellAttributes.FORE_COLOR, CommonDefinitions.SafetyLightYellow);
		SafeOperandIncorrect.Define(StandardCellAttributes.BACK_COLOR, CommonDefinitions.SafetyRed);
		IllegalOperand = new GfxCellAttributes();
		IllegalOperand.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		IllegalOperand.Define(StandardCellAttributes.BACK_COLOR, Color.Red);
		Connector = new GfxCellAttributes();
		Connector.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Connector.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		SafeConnector = new GfxCellAttributes();
		SafeConnector.Define(StandardCellAttributes.FORE_COLOR, CommonDefinitions.SafetyStandardYellow);
		SafeConnector.Define(StandardCellAttributes.BACK_COLOR, CommonDefinitions.SafetyDarkDarkYellow);
		Box = new GfxCellAttributes();
		Box.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Box.Define(StandardCellAttributes.BACK_COLOR, Color.FromArgb(226, 234, 247));
		SafeBox = new GfxCellAttributes();
		SafeBox.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		SafeBox.Define(StandardCellAttributes.BACK_COLOR, CommonDefinitions.SafetyLightYellow);
		OperandContainer = new GfxCellAttributes();
		OperandContainer.Define(StandardCellAttributes.FORE_COLOR, Color.Transparent);
		OperandContainer.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		Address = new GfxCellAttributes();
		Address.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		Address.Define(StandardCellAttributes.BACK_COLOR, Color.LightGray);
		True = new GfxCellAttributes();
		True.Define(StandardCellAttributes.FORE_COLOR, Color.White);
		True.Define(StandardCellAttributes.BACK_COLOR, Color.Blue);
		False = new GfxCellAttributes();
		False.Define(StandardCellAttributes.FORE_COLOR, Color.White);
		False.Define(StandardCellAttributes.BACK_COLOR, Color.Black);
		White = new GfxCellAttributes();
		White.Define(StandardCellAttributes.FORE_COLOR, Color.White);
		White.Define(StandardCellAttributes.BACK_COLOR, Color.White);
		Active = new GfxCellAttributes();
		Active.Define(StandardCellAttributes.FORE_COLOR, Color.White);
		Active.Define(StandardCellAttributes.BACK_COLOR, Color.Blue);
		Inactive = new GfxCellAttributes();
		Inactive.Define(StandardCellAttributes.FORE_COLOR, Color.Gray);
		Inactive.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		Gray = new GfxCellAttributes();
		Gray.Define(StandardCellAttributes.FORE_COLOR, Color.DarkGray);
		Gray.Define(StandardCellAttributes.BACK_COLOR, Color.WhiteSmoke);
		MonitoringBox = new GfxCellAttributes();
		FlowControlBox = new GfxCellAttributes();
		BooleanLiteral = new GfxCellAttributes();
		BooleanLiteral.Define(StandardCellAttributes.BACK_COLOR, Color.Transparent);
		SafeBooleanLiteral = new GfxCellAttributes();
		SafeBooleanLiteral.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		SafeBooleanLiteral.Define(StandardCellAttributes.BACK_COLOR, CommonDefinitions.SafetyStandardYellow);
		Network = new GfxCellAttributes();
		Comment = new GfxCellAttributes();
		ILComment = new GfxCellAttributes();
		SymbolComment = new GfxCellAttributes();
		TrueReached = new GfxCellAttributes();
		FalseReached = new GfxCellAttributes();
		STSnippet = new GfxCellAttributes();
		STSnippet.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		STSnippet.Define(StandardCellAttributes.BACK_COLOR, Color.White);
		Update();
	}

	internal static void Update()
	{
		FontNetwork = new Font(Options.Singleton.Font, Options.Singleton.FontSize);
		FontOperator = new Font(FontNetwork.FontFamily, FontNetwork.Size, FontNetwork.Style | FontStyle.Bold);
		FontMonitoring = new Font(FontNetwork.FontFamily, FontNetwork.Size * 0.9f, FontNetwork.Style);
		FontBooleanLiteral = new Font(Options.Singleton.Font, FontNetwork.Size, Options.Singleton.BooleanFontStyle);
		s_fontAddress = new Font(Options.Singleton.Font, Options.Singleton.FontSize, Options.Singleton.CommentFontStyle);
		s_fontBoxType = new Font(FontNetwork.FontFamily, FontNetwork.Size, FontNetwork.Style | FontStyle.Bold);
		Network.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.MarginFont, Options.Singleton.MarginFontSize, Options.Singleton.MarginFontStyle));
		Network.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.MarginFocusBorderColor);
		Network.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.LineHighlightColor);
		Comment.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize, Options.Singleton.CommentFontStyle));
		Comment.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.CommentForegroundColor);
		Comment.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.CommentHasBackgroundColor ? Options.Singleton.CommentBackgroundColor : Color.Transparent);
		ILComment.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize, Options.Singleton.CommentFontStyle));
		ILComment.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.CommentForegroundColor);
		ILComment.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.CommentHasBackgroundColor ? Options.Singleton.CommentBackgroundColor : Color.WhiteSmoke);
		Title.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize, FontStyle.Italic | FontStyle.Underline));
		PinGroupName.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize, FontStyle.Italic));
		STSnippet.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize));
		Label.Define(StandardCellAttributes.FONT, FontNetwork);
		Operand.Define(StandardCellAttributes.FONT, FontNetwork);
		Operator.Define(StandardCellAttributes.FONT, FontOperator);
		ILOperand.Define(StandardCellAttributes.FONT, FontOperator);
		OnlineILOperand.Define(StandardCellAttributes.FONT, FontNetwork);
		OnlineILOperator.Define(StandardCellAttributes.FONT, FontOperator);
		BoxType.Define(StandardCellAttributes.FONT, s_fontBoxType);
		SafeOperand.Define(StandardCellAttributes.FONT, FontNetwork);
		SafeOperandIncorrect.Define(StandardCellAttributes.FONT, FontNetwork);
		IllegalOperand.Define(StandardCellAttributes.FONT, FontNetwork);
		Connector.Define(StandardCellAttributes.FONT, FontNetwork);
		SafeConnector.Define(StandardCellAttributes.FONT, FontNetwork);
		Box.Define(StandardCellAttributes.FONT, FontNetwork);
		SafeBox.Define(StandardCellAttributes.FONT, FontNetwork);
		Address.Define(StandardCellAttributes.FONT, s_fontAddress);
		SymbolComment.Define(StandardCellAttributes.FONT, new Font(Options.Singleton.Font, Options.Singleton.FontSize, Options.Singleton.CommentFontStyle));
		SymbolComment.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.CommentForegroundColor);
		SymbolComment.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.CommentHasBackgroundColor ? Options.Singleton.CommentBackgroundColor : Color.LightGray);
		Error.Define(StandardCellAttributes.FONT, FontNetwork);
		CriticalError.Define(StandardCellAttributes.FONT, FontNetwork);
		MonitoringBox.Define(StandardCellAttributes.FONT, FontMonitoring);
		MonitoringBox.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.MonitoringForegroundColor);
		MonitoringBox.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.MonitoringBackgroundColor);
		FlowControlBox.Define(StandardCellAttributes.FONT, FontMonitoring);
		FlowControlBox.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.FlowControlForegroundColor);
		FlowControlBox.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.FlowControlBackgroundColor);
		TrueReached.Define(StandardCellAttributes.FONT, FontMonitoring);
		TrueReached.Define(StandardCellAttributes.FORE_COLOR, Color.Blue);
		TrueReached.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.FlowControlBackgroundColor);
		FalseReached.Define(StandardCellAttributes.FONT, FontMonitoring);
		FalseReached.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		FalseReached.Define(StandardCellAttributes.BACK_COLOR, Options.Singleton.FlowControlBackgroundColor);
		BooleanLiteral.Define(StandardCellAttributes.FONT, FontBooleanLiteral);
		BooleanLiteral.Define(StandardCellAttributes.FORE_COLOR, Options.Singleton.BooleanForegroundColor);
		SafeBooleanLiteral.Define(StandardCellAttributes.FONT, FontBooleanLiteral);
		True.Define(StandardCellAttributes.FONT, FontMonitoring);
		False.Define(StandardCellAttributes.FONT, FontMonitoring);
		White.Define(StandardCellAttributes.FONT, FontMonitoring);
		Active.Define(StandardCellAttributes.FONT, FontNetwork);
		Inactive.Define(StandardCellAttributes.FONT, FontNetwork);
		Gray.Define(StandardCellAttributes.FONT, FontMonitoring);
	}
}
