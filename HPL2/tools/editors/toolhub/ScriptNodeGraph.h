/*
 * Copyright © 2026 HPL2_Toolhub Contributors
 *
 * This file is part of HPL2_Toolhub (derived from Amnesia: The Dark Descent).
 *
 * HPL2_Toolhub is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * HPL2_Toolhub is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with HPL2_Toolhub.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef HPL2_TOOLHUB_SCRIPT_NODE_GRAPH_H
#define HPL2_TOOLHUB_SCRIPT_NODE_GRAPH_H

#include "../common/StdAfx.h"
using namespace hpl;

#include <vector>
#include <set>

//--------------------------------------------------------------------

enum eScriptNodeCategory
{
	eScriptNodeCat_Events = 0,
	eScriptNodeCat_Player,
	eScriptNodeCat_DoorsEntities,
	eScriptNodeCat_AudioAtmosphere,
	eScriptNodeCat_MessagesQuests,
	eScriptNodeCat_FlowLogic,
	eScriptNodeCat_Enemies,
	eScriptNodeCat_Overlays,

	eScriptNodeCat_LastEnum
};

enum eScriptParamKind
{
	eScriptParam_String = 0,
	eScriptParam_Float,
	eScriptParam_Int,
	eScriptParam_Bool,
	eScriptParam_Enum,
	eScriptParam_MapAny,
	eScriptParam_MapArea,
	eScriptParam_MapEntity,
	eScriptParam_MapLight,
	eScriptParam_MapSound,
	eScriptParam_MapPathNode,
	eScriptParam_LangCategory,
	eScriptParam_LangEntry,
	eScriptParam_EventSequence,
	eScriptParam_Code
};

struct cScriptNodeParamDef
{
	tString msKey;
	tString msLabel;
	eScriptParamKind mKind;
	tString msDefaultValue;
	tString msEnumOptions; // Pipe-separated e.g. "==|!=|<|>|<=|>="
};

struct cScriptNodeDef
{
	tString msTypeId;
	tString msTitle;
	tString msDescription;
	eScriptNodeCategory mCategory;
	bool mbIsEvent; // True for root/trigger nodes (no input exec pin)
	std::vector<tString> mvOutPinLabels; // Usually {"Next"}, or {"True", "False"}, {"1", "2", "3"}
	std::vector<cScriptNodeParamDef> mvParams;
};

struct cScriptNode
{
	int mlId;
	tString msTypeId;
	float mfX;
	float mfY;
	float mfCustomW; // > 0 for resizable cards (e.g. StickyNote)
	float mfCustomH;
	std::vector<tString> mvParamValues; // Parallel to def->mvParams

	cScriptNode() : mlId(0), mfX(0.0f), mfY(0.0f), mfCustomW(0.0f), mfCustomH(0.0f) {}
};

struct cScriptNodeLink
{
	int mlFromNodeId;
	int mlFromPinIdx;
	int mlToNodeId;

	cScriptNodeLink() : mlFromNodeId(0), mlFromPinIdx(0), mlToNodeId(0) {}
	cScriptNodeLink(int alFrom, int alPin, int alTo)
		: mlFromNodeId(alFrom), mlFromPinIdx(alPin), mlToNodeId(alTo) {}
};

struct cScriptNodeGroup
{
	int mlId;
	tString msTitle;
	float mfX;
	float mfY;
	float mfW;
	float mfH;
	cColor mColor;
	std::vector<int> mvMemberNodeIds;

	cScriptNodeGroup()
		: mlId(0), msTitle("Node Group"), mfX(0.0f), mfY(0.0f), mfW(320.0f), mfH(200.0f),
		  mColor(0.231f, 0.510f, 0.965f, 1.0f) {}
};

//--------------------------------------------------------------------

class cScriptNodeGraph
{
public:
	cScriptNodeGraph();

	void Clear();
	bool IsEmpty() const { return mvNodes.empty() && mvGroups.empty(); }

	// Catalog & category metadata
	static const std::vector<cScriptNodeDef>& GetNodeCatalog();
	static const cScriptNodeDef* FindNodeDef(const tString& asTypeId);
	static const wchar_t* GetCategoryLabel(eScriptNodeCategory aCat);
	static cColor GetCategoryAccentColor(eScriptNodeCategory aCat);
	static const char* GetCategoryIconName(eScriptNodeCategory aCat);

	// Starter templates
	static int GetTemplateCount();
	static const wchar_t* GetTemplateName(int alIdx);
	static const wchar_t* GetTemplateDescription(int alIdx);
	int SpawnTemplate(int alTemplateIdx, float afOriginX, float afOriginY);

	// Node & link CRUD
	cScriptNode* AddNode(const tString& asTypeId, float afX, float afY);
	cScriptNode* AddNodeForMapObject(const tString& asObjName, const tString& asObjCategory, float afX, float afY);
	cScriptNode* DuplicateNode(int alNodeId, float afOffsetX = 36.0f, float afOffsetY = 36.0f);
	bool RemoveNode(int alNodeId);

	cScriptNode* FindNode(int alNodeId);
	const cScriptNode* FindNode(int alNodeId) const;

	// Connects FromNode[FromPin] -> ToNode (supports multiple outgoing fan-out wires per output pin!)
	bool Connect(int alFromNodeId, int alFromPinIdx, int alToNodeId);
	bool DisconnectFromPin(int alFromNodeId, int alFromPinIdx);
	bool DisconnectIntoNode(int alToNodeId);
	bool RemoveLink(int alFromNodeId, int alFromPinIdx, int alToNodeId);
	int GetTargetNodeForPin(int alFromNodeId, int alFromPinIdx) const;
	std::vector<int> GetTargetNodesForPin(int alFromNodeId, int alFromPinIdx) const;
	int GetOutgoingLinkCount(int alFromNodeId, int alFromPinIdx) const;

	// Blender-style Node Groups / Frames
	cScriptNodeGroup* CreateGroup(const tString& asTitle, const std::vector<int>& avNodeIds, const cColor& aColor);
	bool RemoveGroup(int alGroupId, bool abAlsoRemoveNodes = false);
	cScriptNodeGroup* FindGroup(int alGroupId);
	const cScriptNodeGroup* FindGroup(int alGroupId) const;
	cScriptNodeGroup* FindGroupForNode(int alNodeId);
	bool AddNodeToGroup(int alGroupId, int alNodeId);
	void RemoveNodeFromAllGroups(int alNodeId);

	const std::vector<cScriptNode>& GetNodes() const { return mvNodes; }
	std::vector<cScriptNode>& GetNodes() { return mvNodes; }
	const std::vector<cScriptNodeLink>& GetLinks() const { return mvLinks; }
	std::vector<cScriptNodeLink>& GetLinks() { return mvLinks; }
	const std::vector<cScriptNodeGroup>& GetGroups() const { return mvGroups; }
	std::vector<cScriptNodeGroup>& GetGroups() { return mvGroups; }

	// Compilation to clean native Amnesia AngelScript (.hps)
	void SetDebugTraceEnabled(bool abX) { mbDebugTraceEnabled = abX; }
	bool IsDebugTraceEnabled() const { return mbDebugTraceEnabled; }
	tString CompileToHps(int alTabSpaces = 4, bool abEmbedMetadata = true) const;
	tString CompileRegionToHps(int alTabSpaces, bool abEmbedMetadata,
							   bool& abOutHasStart, bool& abOutHasEnter, bool& abOutHasLeave) const;
	tString MergeIntoHpsDocument(const tString& asCurrentDoc, int alTabSpaces = 4) const;
	tString PreviewNodeCode(int alNodeId) const;
	tString PreviewChainCode(int alNodeId) const;
	tString GetNodeCodeSearchNeedle(int alNodeId) const;

	// Single-file metadata comment block serialization
	tString SerializeMetadataBlock() const;
	bool DeserializeFromHpsText(const tString& asHpsText);
	static bool HasEmbeddedGraph(const tString& asHpsText);

	// Helper: safe quoted AngelScript string literal
	static tString EscapeAsString(const tString& asRaw);
	static tString FormatFloatLiteral(const tString& asRaw, const char* apFallback = "1.0f");
	static tString FormatIntLiteral(const tString& asRaw, const char* apFallback = "0");
	static tString FormatBoolLiteral(const tString& asRaw, bool abFallback = true);

protected:
	void EmitPinTargets(int alFromNodeId, int alFromPinIdx, const tString& asIndent, const tString& asTab,
						tString& asOutBody, tString& asOutExtraFuncs,
						int& alDelayCounter, const std::set<int>& asetVisited) const;
	void EmitChain(int alStartNodeId, const tString& asIndent, const tString& asTab,
				   tString& asOutBody, tString& asOutExtraFuncs,
				   int& alDelayCounter, std::set<int>& asetVisited) const;
	void EmitSingleAction(const cScriptNode& aNode, const cScriptNodeDef& aDef,
						  const tString& asIndent, const tString& asTab,
						  tString& asOutBody, tString& asOutExtraFuncs,
						  int& alDelayCounter, std::set<int>& asetVisited) const;

	static tString GetParam(const cScriptNode& aNode, int alIdx, const char* apFallback = "");
	static tString EscapeMetaField(const tString& asRaw);
	static tString UnescapeMetaField(const tString& asRaw);

	int mlNextId;
	int mlNextGroupId;
	bool mbDebugTraceEnabled;
	std::vector<cScriptNode> mvNodes;
	std::vector<cScriptNodeLink> mvLinks;
	std::vector<cScriptNodeGroup> mvGroups;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_NODE_GRAPH_H
