using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCEditor;

internal class UIAdaptionLayer
{
	internal GfxEdAdapter GfxEdAdapter { get; private set; }

	internal PageSelectionAdapter PageSelectionAdapter { get; set; }

	internal ICommandExecutor CutExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.CutExecutor;
			}
			return GfxEdAdapter.CutExecutor;
		}
	}

	internal ICommandExecutor CopyExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.CopyExecutor;
			}
			return GfxEdAdapter.CopyExecutor;
		}
	}

	internal ICommandExecutor PasteExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.PasteExecutor;
			}
			return GfxEdAdapter.PasteExecutor;
		}
	}

	internal ICommandExecutor DeleteExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.DeleteExecutor;
			}
			return GfxEdAdapter.DeleteExecutor;
		}
	}

	internal ICommandExecutor NegateExeutor => GfxEdAdapter.NegateExecutor;

	internal ICommandExecutor ConnectSelectedPinsExecutor => GfxEdAdapter.ConnectSelectedPinsExecutor;

	internal ICommandExecutor EnEnoExecutor => GfxEdAdapter.EnEnoExecutor;

	internal ICommandExecutor<SetResetRef> SetResetRefExecutor => GfxEdAdapter.SetResetRefExecutor;

	internal ICommandExecutor MoveUpExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.MoveUpExecutor;
			}
			return GfxEdAdapter.MoveUpExecutor;
		}
	}

	internal ICommandExecutor MoveDownExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.MoveDownExecutor;
			}
			return GfxEdAdapter.MoveDownExecutor;
		}
	}

	internal ICommandExecutor SendToFrontExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.SendToFrontExecutor;
			}
			return GfxEdAdapter.SendToFrontExecutor;
		}
	}

	internal ICommandExecutor SendToBackExecutor
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.SendToBackExecutor;
			}
			return GfxEdAdapter.SendToBackExecutor;
		}
	}

	internal ICommandExecutor OrderByDataFlowExecutor => GfxEdAdapter.OrderByDataFlowExecutor;

	internal ICommandExecutor OrderByTopologyExecutor => GfxEdAdapter.OrderByTopologyExecutor;

	internal ICommandExecutor<object[]> EditWorkingSheetExecutor => GfxEdAdapter.EditWorkingSheetExecutor;

	internal ICommandExecutor<int[]> EditPageSizeExecutor => GfxEdAdapter.EditPageSizeExecutor;

	internal ICommandExecutor<int> SetExecutionOrderExecutor => GfxEdAdapter.SetExecutionOrderExecutor;

	internal ICommandExecutor EditParametersExecutor => GfxEdAdapter.EditParametersExecutor;

	internal ICommandExecutor ResetPinsExecutor => GfxEdAdapter.ResetPinsExecutor;

	internal ICommandExecutor RemoveUnusedPinsExecutor => GfxEdAdapter.RemoveUnusedPinsExecutor;

	internal ICommandExecutor ConnectionMarkExecutor => GfxEdAdapter.ConnectionMarkExecutor;

	internal ICommandExecutor SelectConnectedPinsExecutor => GfxEdAdapter.SelectConnectedPinsExecutor;

	internal ICommandExecutor AddInputPinToComplexElementExecutor => GfxEdAdapter.AddInputPinToComplexElementExecutor;

	internal ICommandExecutor AddOutputPinToComplexElementExecutor => GfxEdAdapter.AddOutputPinToComplexElementExecutor;

	internal ICommandExecutor IncurPreparedParametersExecutor => GfxEdAdapter.IncurPreparedParametersExecutor;

	internal ICommandExecutor ClearPreparedParametersExecutor => GfxEdAdapter.ClearPreparedParametersExecutor;

	internal ICommandExecutor PrepareBoxForForceExecutor => GfxEdAdapter.PrepareBoxForForceExecutor;

	internal bool IsInputAssistantEnabled
	{
		get
		{
			if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
			{
				return PageSelectionAdapter.IsInputAssistantEnabled;
			}
			return GfxEdAdapter.IsInputAssistantEnabled;
		}
	}

	internal long[] SelectedPageIds
	{
		get
		{
			if (PageSelectionAdapter != null)
			{
				return PageSelectionAdapter.SelectedPageIds;
			}
			return null;
		}
		set
		{
			if (PageSelectionAdapter != null)
			{
				PageSelectionAdapter.SelectedPageIds = value;
				PageSelectionAdapter.Clear();
			}
			GfxEdAdapter.Reload();
		}
	}

	internal int[] SelectedPageIndices
	{
		get
		{
			if (PageSelectionAdapter != null)
			{
				return PageSelectionAdapter.SelectedPageIndices;
			}
			return null;
		}
		set
		{
			if (PageSelectionAdapter != null)
			{
				PageSelectionAdapter.SelectedPageIndices = value;
			}
			GfxEdAdapter.Reload();
		}
	}

	internal void Initalize(GfxEdAdapter gfxEdAdapter)
	{
		GfxEdAdapter = gfxEdAdapter;
	}

	internal void Dispose()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Dispose();
		}
		GfxEdAdapter.Dispose();
	}

	internal void Reload()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Reload();
		}
		GfxEdAdapter.Reload();
	}

	internal void ReloadPageSelectionAdapter()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Reload();
		}
	}

	internal void Save(bool commit)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Save(commit);
		}
		GfxEdAdapter.Save(commit);
	}

	internal void HandleCurrentImplementationObjectReplaced(ICFCImplementationObject implObj, bool changed)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleCurrentImplementationObjectReplaced(implObj, changed);
		}
		GfxEdAdapter.HandleCurrentImplementationObjectReplaced(implObj, changed);
	}

	internal void HandleItemAdded(CFCItemEventArgs e)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleItemAdded(e);
		}
		GfxEdAdapter.HandleItemAdded(e);
	}

	internal void HandleItemChanged(CFCItemChangedEventArgs e)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleItemChanged(e);
		}
		GfxEdAdapter.HandleItemChanged(e);
	}

	internal void HandleItemRemoved(CFCItemEventArgs e)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleItemRemoved(e);
		}
		GfxEdAdapter.HandleItemRemoved(e);
	}

	internal void HandleCurrentStatementChanged(long currentPositionId)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleCurrentStatementChanged(currentPositionId);
		}
		GfxEdAdapter.HandleCurrentStatementChanged(currentPositionId);
	}

	internal void HandleTimer()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.HandleTimer();
		}
		GfxEdAdapter.HandleTimer();
	}

	internal void GetSelection(out long position, out int length)
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			PageSelectionAdapter.GetSelection(out position, out length);
		}
		else
		{
			GfxEdAdapter.GetSelection(out position, out length);
		}
	}

	internal void Select(long position, int length)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Select(position, length);
		}
		GfxEdAdapter.Select(position, length);
	}

	internal IEnumerable<SourceRange> GetSelection()
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			return PageSelectionAdapter.GetSelection();
		}
		return GfxEdAdapter.GetSelection();
	}

	internal void Select(IEnumerable<SourceRange> selection)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Select(selection);
		}
		GfxEdAdapter.Select(selection);
	}

	internal void Select(long[] itemIds, bool ensureVisible)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.Select(itemIds, ensureVisible);
		}
		GfxEdAdapter.Select(itemIds, ensureVisible);
	}

	internal void SelectAll()
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			PageSelectionAdapter.SelectAll();
		}
		else
		{
			GfxEdAdapter.SelectAll();
		}
	}

	internal void DeselectAll()
	{
		GfxEdAdapter.DeselectAll();
	}

	internal void GetCurrentWorkingSheetSettings(out bool bAutoUpdate, out Size size, out Rectangle boundingRectangle)
	{
		GfxEdAdapter.GetCurrentWorkingSheetSettings(out bAutoUpdate, out size, out boundingRectangle);
	}

	internal void GetCurrentPageSize(out Size pageSize, out int marginWidth)
	{
		GfxEdAdapter.GetCurrentPageSize(out pageSize, out marginWidth);
	}

	internal int SelectExecutionOrder()
	{
		return GfxEdAdapter.SelectExecutionOrder();
	}

	internal void BeginUpdate(bool structuralChanges)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.BeginUpdate();
		}
		GfxEdAdapter.BeginUpdate(structuralChanges);
	}

	internal void EndUpdate(bool structuralChanges)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.EndUpdate();
		}
		GfxEdAdapter.EndUpdate(structuralChanges);
	}

	internal void AdaptGlobalDisplayMode()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.AdaptGlobalDisplayMode();
		}
		GfxEdAdapter.AdaptGlobalDisplayMode();
	}

	internal void AdaptOnlineMode()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.AdaptOnlineMode();
		}
		GfxEdAdapter.AdaptOnlineMode();
	}

	internal IInputAssistantCategory[] GetInputAssistantCategories()
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			return PageSelectionAdapter.GetInputAssistantCategories();
		}
		return GfxEdAdapter.GetInputAssistantCategories();
	}

	internal void InputAssistantCompleted(string text)
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			PageSelectionAdapter.InputAssistantCompleted(text);
		}
		else
		{
			GfxEdAdapter.InputAssistantCompleted(text);
		}
	}

	internal void SetVisible(bool visible)
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.SetVisible(visible);
		}
		GfxEdAdapter.SetVisible(visible);
	}

	internal void EnableVisibilityChangedNotification()
	{
		if (PageSelectionAdapter != null)
		{
			PageSelectionAdapter.EnableVisibilityChangedNotification();
		}
		GfxEdAdapter.EnableVisibilityChangedNotification();
	}

	internal string GetInstancePath(long nPosition)
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			return PageSelectionAdapter.GetInstancePath(nPosition);
		}
		return GfxEdAdapter.GetInstancePath(nPosition);
	}

	internal string GetPreselectedType(long nPosition)
	{
		if (PageSelectionAdapter != null && PageSelectionAdapter.IsFocused)
		{
			return PageSelectionAdapter.GetPreselectedType(nPosition);
		}
		return GfxEdAdapter.GetPreselectedType(nPosition);
	}
}
