using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels.Renderer;

internal sealed class StructureComponentRValueTreeTableViewRendererEditor : SingleLineIECTextEditorControlTreeTableViewEditor
{
	internal StructureComponentRValueTreeTableViewRendererEditor(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, int iMinWidth, IsRowActive isRowActive, IAlarmObjectEditorModelListener alarmObjectEditorModelListener, AbstractTreeTableModel treeTableModel)
		: base(iProjectHandle, applObjectGuid, inputAssistantCategories, intelliSenseCategories, iMinWidth, isRowActive, alarmObjectEditorModelListener, treeTableModel)
	{
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (ExistsProblem(node, 1))
		{
			if (node == null || g == null)
			{
				return;
			}
			TreeTableView view = node.View;
			if (view != null)
			{
				Brush foreColorBrush = GetForeColorBrush(node, nColumnIndex);
				Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
				string text = null;
				if (HasUnsupportedType(node))
				{
					text = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(Strings.UnsupportedType_Error, bounds.Width, view.Font);
				}
				else if (IsEmptyMandatoryParameter(node))
				{
					text = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(Strings.PleaseEnterExpressionToAssign_Text, bounds.Width, view.Font);
				}
				if (text != null)
				{
					g.DrawString(text, view.Font, foreColorBrush, bounds.Left, bounds.Top);
				}
				DrawCellProblemIndicating(node, nColumnIndex, g);
			}
		}
		else
		{
			base.DrawCell(node, nColumnIndex, g);
		}
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (!HasUnsupportedType(node))
		{
			return IsEmptyMandatoryParameter(node);
		}
		return true;
	}

	private bool HasUnsupportedType(TreeTableViewNode node)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (node.CellValues[1] is TypeClass)
		{
			return !StructureComponentTypeTreeTableViewRenderer.IsSupportedType((TypeClass)node.CellValues[1]);
		}
		return true;
	}

	private bool IsEmptyMandatoryParameter(TreeTableViewNode node)
	{
		if (node.CellValues[2] is bool)
		{
			if ((bool)node.CellValues[2])
			{
				return string.IsNullOrEmpty(node.CellValues[3] as string);
			}
			return false;
		}
		return true;
	}
}
