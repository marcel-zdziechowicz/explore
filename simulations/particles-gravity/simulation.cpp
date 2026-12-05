#include "explore/logger.hpp"
#include <vector>
#include <random>
#include <print>

#include <explore/explore.hpp>

using Explore::API;

static constexpr int SIZE = 1'000;

struct ExploreSimulation_Data {
	float x[SIZE],
				y[SIZE],
				z[SIZE],
				m[SIZE],
				vx[SIZE],
				vy[SIZE],
				vz[SIZE];
} particles {};

void Explore::Simulations::RunStep(API& explore, double) {
	explore.Log(Explore::DEBUG, "Gravity Simulation - RunStep");
	std::vector<float> net_forces(3 * SIZE);
	
	for (int i = 0; i < SIZE; i++) {
		net_forces[i] = {};
		for (int j = 0; j < SIZE; j++) {
			if (i == j) continue;

			float dx		= (particles.x[j] - particles.x[i]);
			float dy		= (particles.y[j] - particles.y[i]);
			float dz		= (particles.z[j] - particles.z[i]);
			float d  		= std::sqrt(dx*dx + dy*dy + dz*dz);
			float force = 69.0f * (particles.m[i] * particles.m[j]) / (d * d);

			net_forces[i + 0] += (dx / d) * force;
			net_forces[i + 1] += (dy / d) * force;
			net_forces[i + 2] += (dz / d) * force;
		}
	}

	for (int i = 0, j = 0; i < SIZE; i++, j += 3) {
		particles.vx[i] += net_forces[j + 0] / particles.m[i];
		particles.vy[i] += net_forces[j + 1] / particles.m[i];
		particles.vz[i] += net_forces[j + 2] / particles.m[i];

		particles.x[i] += particles.vx[i];
		particles.y[i] += particles.vy[i];
		particles.z[i] += particles.vz[i];
	}
}

void Explore::Simulations::Cleanup(API& explore) {
	explore.Log(Explore::DEBUG, "Gravity Simulation - Cleanup");
}

extern "C"
__attribute__((visibility("default")))
bool ExploreSimulation_Init(API& explore, Explore::Simulations::Simulation& simulation) {
	explore.Log(Explore::DEBUG, "Gravity Simulation - Init");

	std::mt19937 rng{2137};
	std::uniform_real_distribution<float> pos{-30.0f, 30.0f};
	std::uniform_real_distribution<float> mass{0.5f, 3.0f};

	for (int i = 0; i < SIZE; i++) {
		particles.x[i] = pos(rng);
		particles.y[i] = pos(rng);
		particles.z[i] = pos(rng);
		particles.m[i] = mass(rng);
	}

	simulation = Explore::Simulations::Simulation {
		.name = "Gravity Simulation",
		.description = "Newtonian particles gravity simulation.",
		.author = "Marcel 'zdzichu' Zdziechowicz",
		.version = "1.0",
		.data = static_cast<void*>(&particles),
		.RunStep = Explore::Simulations::RunStep,
		.Cleanup = Explore::Simulations::Cleanup,
		.path = simulation.path,
		.handle = simulation.handle
	};

	return true;
}
