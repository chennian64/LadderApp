using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels.Renderer;

internal sealed class StructureComponentTypeTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer
{
	internal static bool IsSupportedType(TypeClass type)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		return APEnvironment.CallNotifiable.IsSupportedType(type);
	}

	internal StructureComponentTypeTreeTableViewRenderer(int iMinWidth)
		: base(iMinWidth, bDisabled: false)
	{
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (node.CellValues[nColumnIndex] is TypeClass)
		{
			return !IsSupportedType((TypeClass)node.CellValues[nColumnIndex]);
		}
		return true;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view != null)
		{
			string text = null;
			Brush foreColorBrush = GetForeColorBrush(node, nColumnIndex);
			if (node.CellValues[nColumnIndex] is TypeClass)
			{
				TypeClass val = (TypeClass)node.CellValues[nColumnIndex];
				text = ((object)(TypeClass)(ref val)).ToString();
			}
			if (text != null)
			{
				Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
				string truncatedText = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(text, bounds.Width, view.Font);
				g.DrawString(truncatedText, view.Font, foreColorBrush, bounds.Left, bounds.Top);
				DrawCellProblemIndicating(node, nColumnIndex, g);
			}
		}
	}

	protected override string ConvertToString(object value)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		if (value is TypeClass val)
		{
			return ((object)(TypeClass)(ref val)).ToString();
		}
		return string.Empty;
	}
}
