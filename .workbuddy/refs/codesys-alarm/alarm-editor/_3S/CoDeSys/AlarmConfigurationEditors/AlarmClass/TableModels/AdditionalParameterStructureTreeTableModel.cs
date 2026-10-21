using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels.Renderer;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

public sealed class AdditionalParameterStructureTreeTableModel : AbstractTreeTableModel
{
	internal delegate void AdditionalParameterStructureEventHandler(AdditionalParameterStructureTreeTableNode node, int iRow, int iCol, object value);

	private sealed class MinimumWidthLabelTreeTableViewRenderer : ColumnWidthPreservingTreeTableRenderer
	{
		private int _iMinWidth;

		internal MinimumWidthLabelTreeTableViewRenderer(int iMinWidth)
			: base(bPathEllipses: false)
		{
			_iMinWidth = iMinWidth;
		}

		public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
		{
			if (IsStoredColumnWidthAvailable(node, nColumnIndex))
			{
				return base.GetPreferredWidth(node, nColumnIndex, g);
			}
			int preferredWidth = base.GetPreferredWidth(node, nColumnIndex, g);
			if (_iMinWidth < preferredWidth)
			{
				return preferredWidth;
			}
			return _iMinWidth;
		}
	}

	internal event AdditionalParameterStructureEventHandler AdditionalParameterStructureChanged;

	internal AdditionalParameterStructureTreeTableModel(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		base.UnderlyingModel.AddColumn(Strings.AdditionalParameterStructureLValue_Title, HorizontalAlignment.Left, new MinimumWidthLabelTreeTableViewRenderer(170), TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.AdditionalParameterStructureType_Title, HorizontalAlignment.Left, new StructureComponentTypeTreeTableViewRenderer(110), TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.AdditionalParameterStructureMandatory_Title, HorizontalAlignment.Center, CheckBoxTreeTableViewRenderer.CheckBox, CheckBoxTreeTableViewEditor.CheckBox, bEditable: false);
		StructureComponentRValueTreeTableViewRendererEditor structureComponentRValueTreeTableViewRendererEditor = new StructureComponentRValueTreeTableViewRendererEditor(iProjectHandle, applObjectGuid, inputAssistantCategories, intelliSenseCategories, 320, IsAlwaysEditable, alarmObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(Strings.AdditionalParameterStructureRValue_Title, HorizontalAlignment.Left, structureComponentRValueTreeTableViewRendererEditor, structureComponentRValueTreeTableViewRendererEditor, bEditable: true);
	}

	internal void SetStructureComponentAssignments(IStructureComponentAssignment[] structureComponentAssignments)
	{
		int childCount = base.UnderlyingModel.Sentinel.ChildCount;
		for (int i = 0; i < childCount; i++)
		{
			base.UnderlyingModel.RemoveRootNode(0);
		}
		if (structureComponentAssignments != null && structureComponentAssignments.Length != 0)
		{
			for (int j = 0; j < structureComponentAssignments.Length; j++)
			{
				AdditionalParameterStructureTreeTableNode node = new AdditionalParameterStructureTreeTableNode(structureComponentAssignments[j], this);
				base.UnderlyingModel.AddRootNode(node);
			}
		}
	}

	private bool IsAlwaysEditable(TreeTableViewNode node)
	{
		return true;
	}

	internal void RaiseChanged(AdditionalParameterStructureTreeTableNode node)
	{
		base.RaiseChanged(new TreeTableModelEventArgs(base.Sentinel, base.Sentinel.GetIndex(node), node));
	}

	internal void RaiseAdditionalParameterStructureChanged(AdditionalParameterStructureTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.AdditionalParameterStructureChanged != null)
		{
			this.AdditionalParameterStructureChanged(node, iRow, iCol, value);
		}
	}
}
